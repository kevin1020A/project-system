// db.h
#include <stdio.h>

#ifndef DB_H
#define DB_H

#define MAX_NAME 32
#define HASH_SIZE 1024

typedef struct {
    int id;
    char name[MAX_NAME];
    int age;
    int deleted;
} Record;

#define RECORD_SIZE sizeof(Record)

/* ===== BONUS: hash index entry ===== */
typedef struct {
    int used;
    int id;
    char key[MAX_NAME];
} HashEntry;

FILE *db_open(const char *path);
int db_insert(FILE *f, const char *name, int age);
int db_lookup(FILE *f, int id, Record *out);
int db_update(FILE *f, int id, const char *name, int age);
int db_delete(FILE *f, int id);
void db_list(FILE *f);
int db_compact(const char *path);

/* ===== BONUS: search by name in O(1) average using a hash index ===== */
void db_index_build(FILE *f);
int db_find_by_name(FILE *f, const char *name, Record *out);

#endif