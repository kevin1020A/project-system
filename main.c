
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <commctrl.h>
#include <stdio.h>
#include <string.h>
#include "db.h"

#define ID_NAME 101
#define ID_AGE 102
#define ID_ID 103
#define ID_ADD 104
#define ID_UPDATE 105
#define ID_DELETE 106
#define ID_FIND 107
#define ID_REFRESH 108
#define ID_COMPACT 109
#define ID_STATUS 110
#define ID_LIST 111

static FILE *db;
static HWND list_view, name_edit, age_edit, id_edit, status_bar;
static const char *db_path = "store.db";

static void status(const char *message) { SetWindowTextA(status_bar, message); }

static void refresh_records(void) {
    ListView_DeleteAllItems(list_view);
    fseek(db, 0, SEEK_SET);
    Record record;
    while (fread(&record, sizeof(record), 1, db) == 1) {
        if (record.deleted) continue;
        char id[24], age[24];
        LVITEMA item = {0};
        item.mask = LVIF_TEXT;
        item.iItem = ListView_GetItemCount(list_view);
        snprintf(id, sizeof(id), "%d", record.id);
        snprintf(age, sizeof(age), "%d", record.age);
        item.pszText = id;
        int row = ListView_InsertItem(list_view, &item);
        ListView_SetItemText(list_view, row, 1, record.name);
        ListView_SetItemText(list_view, row, 2, age);
    }
}

static int read_inputs(char *name, int *age, int *id, int needs_name, int needs_age, int needs_id) {
    char buffer[64];
    if (needs_name) {
        GetWindowTextA(name_edit, name, MAX_NAME);
        if (!name[0]) { status("Enter a name first."); return 0; }
    }
    if (needs_age) {
        GetWindowTextA(age_edit, buffer, sizeof(buffer));
        char *end;
        long value = strtol(buffer, &end, 10);
        if (!buffer[0] || *end || value < 0 || value > 150) { status("Enter an age from 0 to 150."); return 0; }
        *age = (int)value;
    }
    if (needs_id) {
        GetWindowTextA(id_edit, buffer, sizeof(buffer));
        char *end;
        long value = strtol(buffer, &end, 10);
        if (!buffer[0] || *end || value < 0 || value > 2147483647L) { status("Enter a valid record ID."); return 0; }
        *id = (int)value;
    }
    return 1;
}

static void add_control(HWND parent, const char *cls, const char *text, DWORD style,
                        int x, int y, int w, int h, int id) {
    CreateWindowExA(0, cls, text, WS_CHILD | WS_VISIBLE | style, x, y, w, h,
                    parent, (HMENU)(INT_PTR)id, GetModuleHandleA(NULL), NULL);
}

static void select_record(int row) {
    if (row < 0) return;
    char id[24], name[MAX_NAME], age[24];
    ListView_GetItemText(list_view, row, 0, id, sizeof(id));
    ListView_GetItemText(list_view, row, 1, name, sizeof(name));
    ListView_GetItemText(list_view, row, 2, age, sizeof(age));
    SetWindowTextA(id_edit, id);
    SetWindowTextA(name_edit, name);
    SetWindowTextA(age_edit, age);
}

static LRESULT CALLBACK window_proc(HWND hwnd, UINT message, WPARAM wp, LPARAM lp) {
    switch (message) {
    case WM_CREATE: {
        INITCOMMONCONTROLSEX controls = { sizeof(controls), ICC_LISTVIEW_CLASSES };
        HMODULE common_controls = LoadLibraryA("comctl32.dll");
        if (common_controls) {
            BOOL (WINAPI *init_controls)(const INITCOMMONCONTROLSEX *) =
                (BOOL (WINAPI *)(const INITCOMMONCONTROLSEX *))GetProcAddress(common_controls, "InitCommonControlsEx");
            if (init_controls) init_controls(&controls);
        }
        add_control(hwnd, "STATIC", "ID", 0, 16, 16, 36, 22, 0);
        id_edit = CreateWindowExA(WS_EX_CLIENTEDGE, "EDIT", "", WS_CHILD|WS_VISIBLE|ES_AUTOHSCROLL, 48, 12, 80, 26, hwnd, (HMENU)(INT_PTR)ID_ID, GetModuleHandleA(NULL), NULL);
        add_control(hwnd, "STATIC", "Name", 0, 142, 16, 45, 22, 0);
        name_edit = CreateWindowExA(WS_EX_CLIENTEDGE, "EDIT", "", WS_CHILD|WS_VISIBLE|ES_AUTOHSCROLL, 190, 12, 180, 26, hwnd, (HMENU)(INT_PTR)ID_NAME, GetModuleHandleA(NULL), NULL);
        add_control(hwnd, "STATIC", "Age", 0, 384, 16, 35, 22, 0);
        age_edit = CreateWindowExA(WS_EX_CLIENTEDGE, "EDIT", "", WS_CHILD|WS_VISIBLE|ES_AUTOHSCROLL|ES_NUMBER, 420, 12, 60, 26, hwnd, (HMENU)(INT_PTR)ID_AGE, GetModuleHandleA(NULL), NULL);
        add_control(hwnd, "BUTTON", "Add", BS_PUSHBUTTON, 494, 12, 76, 28, ID_ADD);
        add_control(hwnd, "BUTTON", "Update", BS_PUSHBUTTON, 576, 12, 76, 28, ID_UPDATE);
        add_control(hwnd, "BUTTON", "Delete", BS_PUSHBUTTON, 658, 12, 76, 28, ID_DELETE);
        add_control(hwnd, "BUTTON", "Find name", BS_PUSHBUTTON, 740, 12, 90, 28, ID_FIND);
        add_control(hwnd, "BUTTON", "Refresh", BS_PUSHBUTTON, 836, 12, 76, 28, ID_REFRESH);
        add_control(hwnd, "BUTTON", "Compact", BS_PUSHBUTTON, 918, 12, 82, 28, ID_COMPACT);
        list_view = CreateWindowExA(WS_EX_CLIENTEDGE, WC_LISTVIEWA, "", WS_CHILD|WS_VISIBLE|LVS_REPORT|LVS_SINGLESEL|LVS_SHOWSELALWAYS,
                                     16, 54, 984, 590, hwnd, (HMENU)(INT_PTR)ID_LIST, GetModuleHandleA(NULL), NULL);
        ListView_SetExtendedListViewStyle(list_view, LVS_EX_FULLROWSELECT|LVS_EX_GRIDLINES);
        LVCOLUMNA column = {0}; column.mask = LVCF_TEXT|LVCF_WIDTH;
        column.pszText = "ID"; column.cx = 90; ListView_InsertColumn(list_view, 0, &column);
        column.pszText = "Name"; column.cx = 600; ListView_InsertColumn(list_view, 1, &column);
        column.pszText = "Age"; column.cx = 150; ListView_InsertColumn(list_view, 2, &column);
        status_bar = CreateWindowExA(0, STATUSCLASSNAMEA, "Ready", WS_CHILD|WS_VISIBLE,
                                     0, 0, 0, 0, hwnd, (HMENU)(INT_PTR)ID_STATUS, GetModuleHandleA(NULL), NULL);
        refresh_records();
        return 0;
    }
    case WM_SIZE: {
        RECT r; GetClientRect(hwnd, &r);
        SendMessageA(status_bar, WM_SIZE, 0, 0);
        RECT sr; GetWindowRect(status_bar, &sr);
        int sh = sr.bottom - sr.top;
        MoveWindow(list_view, 16, 54, r.right - 32, r.bottom - 66 - sh, TRUE);
        return 0;
    }
    case WM_NOTIFY:
        if (((NMHDR *)lp)->idFrom == ID_LIST && ((NMHDR *)lp)->code == LVN_ITEMCHANGED) {
            NMLISTVIEW *change = (NMLISTVIEW *)lp;
            if ((change->uNewState & LVIS_SELECTED) && !(change->uOldState & LVIS_SELECTED)) select_record(change->iItem);
        }
        return 0;
    case WM_COMMAND: {
        char name[MAX_NAME]; int age = 0, id = 0; Record found;
        switch (LOWORD(wp)) {
        case ID_ADD:
            if (!read_inputs(name, &age, &id, 1, 1, 0)) break;
            id = db_insert(db, name, age);
            if (id >= 0) { db_index_build(db); refresh_records(); SetWindowTextA(id_edit, ""); status("Record added."); }
            else status("Could not add record.");
            break;
        case ID_UPDATE:
            if (!read_inputs(name, &age, &id, 1, 1, 1)) break;
            if (db_update(db, id, name, age)) { db_index_build(db); refresh_records(); status("Record updated."); }
            else status("Record ID was not found.");
            break;
        case ID_DELETE:
            if (!read_inputs(name, &age, &id, 0, 0, 1)) break;
            if (db_delete(db, id)) { db_index_build(db); refresh_records(); status("Record deleted."); }
            else status("Record ID was not found.");
            break;
        case ID_FIND:
            if (!read_inputs(name, &age, &id, 1, 0, 0)) break;
            if (db_find_by_name(db, name, &found)) { refresh_records(); for (int i=0; i<ListView_GetItemCount(list_view); i++) { char value[24]; ListView_GetItemText(list_view, i, 0, value, sizeof(value)); if (atoi(value)==found.id) { ListView_SetItemState(list_view, i, LVIS_SELECTED|LVIS_FOCUSED, LVIS_SELECTED|LVIS_FOCUSED); ListView_EnsureVisible(list_view, i, FALSE); break; } } status("Match selected."); }
            else status("No record with that name.");
            break;
        case ID_REFRESH: refresh_records(); status("Records refreshed."); break;
        case ID_COMPACT:
            fclose(db); db = NULL;
            if (db_compact(db_path)) {
                db = db_open(db_path);
                if (db) { db_index_build(db); refresh_records(); status("Database compacted."); }
                else status("Compacted database, but could not reopen it.");
            } else { db = db_open(db_path); status("Could not compact database."); }
            return 0;
        }
        return 0;
    }
    case WM_DESTROY:
        if (db) fclose(db);
        PostQuitMessage(0); return 0;
    }
    return DefWindowProcA(hwnd, message, wp, lp);
}

int main(void) {
    HINSTANCE instance = GetModuleHandleA(NULL);
    db = db_open(db_path);
    if (!db) { MessageBoxA(NULL, "Cannot open store.db (file may be corrupted).", "Store", MB_ICONERROR); return 1; }
    db_index_build(db);
    WNDCLASSA wc = {0}; wc.lpfnWndProc = window_proc; wc.hInstance = instance;
    wc.lpszClassName = "StoreDatabaseWindow"; wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW+1);
    RegisterClassA(&wc);
    HWND hwnd = CreateWindowExA(0, wc.lpszClassName, "Store Database", WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT, CW_USEDEFAULT, 1040, 720, NULL, NULL, instance, NULL);
    if (!hwnd) { fclose(db); return 1; }
    ShowWindow(hwnd, SW_SHOW); UpdateWindow(hwnd);
    MSG msg; while (GetMessageA(&msg, NULL, 0, 0) > 0) { TranslateMessage(&msg); DispatchMessageA(&msg); }
    return (int)msg.wParam;
}
