#include <stdio.h>
#include <string.h>
#include "db.h"

/* ===== BONUS: in-memory hash index (linear probing) ===== */
static HashEntry g_index[HASH_SIZE];

static unsigned int hash_name(const char *s) {
    unsigned int h = 5381;
    while (*s != '\0') {
        h = h * 33 + (unsigned char)*s;
        s++;
    }
    return h % HASH_SIZE;
}

FILE *db_open(const char *path) {
    FILE *f = fopen(path, "r+b");
    if (f == NULL) {
        f = fopen(path, "w+b");
    }
    if (f == NULL) return NULL;

    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    if (size % (long)RECORD_SIZE != 0) {
        fclose(f);
        return NULL;
    }
    return f;
}

int db_insert(FILE *f, const char *name, int age) {
    if (name == NULL || strlen(name) == 0) return -2;

    fseek(f, 0, SEEK_END);
    int count = (int)(ftell(f) / RECORD_SIZE);

    Record r;
    int slot = -1;

    for (int i = 0; i < count; i++) {
        fseek(f, (long)i * RECORD_SIZE, SEEK_SET);
        if (fread(&r, sizeof(Record), 1, f) != 1) break;
        if (r.deleted) {
            slot = i;
            break;
        }
    }

    if (slot == -1) slot = count;

    memset(&r, 0, sizeof(Record));
    r.id = slot;
    strncpy(r.name, name, MAX_NAME - 1);
    r.age = age;
    r.deleted = 0;

    fseek(f, (long)slot * RECORD_SIZE, SEEK_SET);
    if (fwrite(&r, sizeof(Record), 1, f) != 1) return -1;
    fflush(f);
    return slot;
}

int db_lookup(FILE *f, int id, Record *out) {
    if (id < 0) return 0;
    fseek(f, (long)id * RECORD_SIZE, SEEK_SET);
    if (fread(out, sizeof(Record), 1, f) != 1) return 0;
    if (out->deleted) return 0;
    return 1;
}

int db_update(FILE *f, int id, const char *name, int age) {
    Record r;
    if (!db_lookup(f, id, &r)) return 0;

    memset(r.name, 0, MAX_NAME);
    strncpy(r.name, name, MAX_NAME - 1);
    r.age = age;

    fseek(f, (long)id * RECORD_SIZE, SEEK_SET);
    if (fwrite(&r, sizeof(Record), 1, f) != 1) return 0;
    fflush(f);
    return 1;
}

int db_delete(FILE *f, int id) {
    Record r;
    if (!db_lookup(f, id, &r)) return 0;

    r.deleted = 1;
    fseek(f, (long)id * RECORD_SIZE, SEEK_SET);
    if (fwrite(&r, sizeof(Record), 1, f) != 1) return 0;
    fflush(f);
    return 1;
}

void db_list(FILE *f) {
    Record r;
    int live = 0;
    fseek(f, 0, SEEK_SET);
    while (fread(&r, sizeof(Record), 1, f) == 1) {
        if (r.deleted) {
            printf("[%d] (deleted)\n", r.id);
        } else {
            printf("[%d] %s | %d\n", r.id, r.name, r.age);
            live++;
        }
    }
    printf("live records: %d\n", live);
}

int db_compact(const char *path) {
    FILE *in = fopen(path, "rb");
    if (in == NULL) return 0;

    FILE *tmp = fopen("store.tmp", "w+b");
    if (tmp == NULL) {
        fclose(in);
        return 0;
    }

    Record r;
    int new_id = 0;

    while (fread(&r, sizeof(Record), 1, in) == 1) {
        if (r.deleted) continue;
        r.id = new_id++;
        if (fwrite(&r, sizeof(Record), 1, tmp) != 1) {
            fclose(in);
            fclose(tmp);
            return 0;
        }
    }

    fclose(in);
    fclose(tmp);

    remove(path);
    if (rename("store.tmp", path) != 0) return 0;

    return 1;
}

/* ===== BONUS: rebuild the hash index by scanning the file once ===== */
void db_index_build(FILE *f) {
    memset(g_index, 0, sizeof(g_index));

    Record r;
    fseek(f, 0, SEEK_SET);
    while (fread(&r, sizeof(Record), 1, f) == 1) {
        if (r.deleted) continue;

        unsigned int h = hash_name(r.name);
        for (int i = 0; i < HASH_SIZE; i++) {
            unsigned int p = (h + i) % HASH_SIZE;
            if (!g_index[p].used) {
                g_index[p].used = 1;
                g_index[p].id = r.id;
                strncpy(g_index[p].key, r.name, MAX_NAME - 1);
                break;
            }
        }
    }
}

/* ===== BONUS: search by name, average O(1) instead of O(n) scan ===== */
int db_find_by_name(FILE *f, const char *name, Record *out) {
    unsigned int h = hash_name(name);
    for (int i = 0; i < HASH_SIZE; i++) {
        unsigned int p = (h + i) % HASH_SIZE;
        if (!g_index[p].used) return 0;
        if (strcmp(g_index[p].key, name) == 0) {
            return db_lookup(f, g_index[p].id, out);
        }
    }
    return 0;
}