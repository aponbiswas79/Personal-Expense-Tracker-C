/* ================================================================
 * PERSONAL EXPENSE TRACKER
 * ----------------------------------------------------------------
 * A menu-driven console application written entirely in standard
 * C17. This is a single-file merge of a modular multi-file project
 * (originally: main.c, expense.c, file_manager.c, statistics.c,
 * search.c, utils.c, auth.c) — all functionality is preserved,
 * only reorganized into one translation unit.
 *
 * Sections in this file, in order:
 *   1. System includes
 *   2. Constants, data structures, global state
 *   3. Function prototypes (all modules)
 *   4. Expense management            (was expense.c)
 *   5. File / persistence management (was file_manager.c)
 *   6. Statistics & reports          (was statistics.c)
 *   7. Search & sort                 (was search.c)
 *   8. Utility / input / validation  (was utils.c)
 *   9. Authentication (masked login) (was auth.c)
 *  10. main()                        (was main.c)
 *
 * Compile:
 *   gcc -std=c17 -Wall -Wextra -o expense_tracker expense_tracker_fixed.c -lm
 *
 * Run:
 *   ./expense_tracker
 * ================================================================ */

/* ---------- 1. System includes ---------- */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#ifdef _WIN32
    #include <conio.h>
#else
    #include <termios.h>
    #include <unistd.h>
#endif

/* ---------- 2. Constants, data structures, global state ---------- */

#define MAX_EXPENSES        1000   /* maximum expenses the app can hold      */
#define MAX_DESC_LEN        100    /* max length of a description string     */
#define MAX_CATEGORY_LEN    20     /* max length of a category name          */
#define MAX_DATE_LEN        11     /* "YYYY-MM-DD" + '\0'                    */
#define MAX_PAYMENT_LEN     20     /* max length of payment-method string    */
#define DATA_FILE           "data/expenses.dat"
#define BACKUP_FILE         "data/expenses_backup.dat"
#define USER_FILE           "data/users.txt"
#define BUDGET_FILE         "data/budget.txt"

#define CATEGORY_COUNT 8
extern const char *CATEGORY_LIST[]; /* defined below, in the expense section */

typedef struct {
    int  id;                              /* unique expense ID              */
    double amount;                        /* expense amount (must be > 0)   */
    char category[MAX_CATEGORY_LEN];      /* one of CATEGORY_LIST           */
    char date[MAX_DATE_LEN];              /* format YYYY-MM-DD              */
    char description[MAX_DESC_LEN];       /* free text description          */
    char payment_method[MAX_PAYMENT_LEN]; /* e.g. Cash, Card, Mobile Banking*/
    int  active;                          /* 1 = active, 0 = deleted (tomb) */
} Expense;

/* Global in-memory expense store, shared by every function in this file. */
Expense expenses[MAX_EXPENSES];
int expense_count = 0;     /* number of slots currently used (incl. deleted) */
int next_expense_id = 1;   /* next ID to assign to a new expense             */

/* ---------- 3. Function prototypes (all modules) ---------- */

/* -- expense management -- */
void add_expense(void);
void view_expenses(void);
void edit_expense(void);
void delete_expense(void);
int  find_expense_index_by_id(int id);
void print_expense_row(const Expense *e);
void print_table_header(void);
int  count_active_expenses(void);
double sum_active_expenses(void);

/* -- file / persistence management -- */
int  load_expenses_from_file(void);
int  save_expenses_to_file(void);
void backup_data(void);
int  restore_from_backup(void);
void export_report_csv(void);
double load_budget(void);
void   save_budget(double budget);
int  load_user(char *username_out, char *password_hash_out);
void save_user(const char *username, const char *password_hash);
int  user_exists(void);

/* -- statistics & reports -- */
void show_statistics(void);
void budget_menu(void);
void check_budget_warning(void);
void generate_report_menu(void);
void show_statistics_body_for_report(void);

/* -- search & sort -- */
void search_menu(void);
void search_by_id(void);
void search_by_category(void);
void search_by_date(void);
void search_by_amount_range(void);
void search_by_keyword(void);
void sort_menu(void);

static void ensure_data_directories(void);

/* -- utility / input / validation -- */
int    read_int(const char *prompt);
int    read_int_in_range(const char *prompt, int min, int max);
double read_double_positive(const char *prompt);
void   read_line(const char *prompt, char *buffer, int size);
void   clear_input_buffer(void);
int  is_valid_date(const char *date);
int  is_valid_category(const char *category);
void to_lower_str(char *dst, const char *src);
int  str_contains_ci(const char *haystack, const char *needle);
void trim_newline(char *s);
void press_enter_to_continue(void);
void print_separator(void);
void print_categories_menu(void);
int  choose_category(char *out_category);

/* -- authentication -- */
int authenticate_user(void);


/* ================= from expense.c ================= */
/* ============================================================
 * expense.c
 * Implementation of core expense operations: add, view, edit,
 * delete, and small helper/query functions used by other
 * modules (statistics, search, sorting).
 * ============================================================ */


/* Fixed category list used across the whole application */
const char *CATEGORY_LIST[CATEGORY_COUNT] = {
    "Food", "Transport", "Education", "Shopping",
    "Entertainment", "Medical", "Bills", "Other"
};

/* ------------------------------------------------------------
 * find_expense_index_by_id
 * Linear search for an ACTIVE expense with the given id.
 * Returns its index in the array, or -1 if not found.
 * ------------------------------------------------------------ */
int find_expense_index_by_id(int id) {
    int i;
    for (i = 0; i < expense_count; i++) {
        if (expenses[i].active && expenses[i].id == id) {
            return i;
        }
    }
    return -1;
}

/* ------------------------------------------------------------
 * count_active_expenses / sum_active_expenses
 * Small helpers reused by statistics.c and view_expenses().
 * ------------------------------------------------------------ */
int count_active_expenses(void) {
    int i, count = 0;
    for (i = 0; i < expense_count; i++) {
        if (expenses[i].active) count++;
    }
    return count;
}

double sum_active_expenses(void) {
    int i;
    double total = 0.0;
    for (i = 0; i < expense_count; i++) {
        if (expenses[i].active) total += expenses[i].amount;
    }
    return total;
}

/* ------------------------------------------------------------
 * print_table_header / print_expense_row
 * Shared table-formatting helpers used by view_expenses(),
 * search.c and statistics.c so every listing looks consistent.
 * ------------------------------------------------------------ */
void print_table_header(void) {
    printf("%-5s %-12s %-14s %-12s %-12s %-25s\n",
           "ID", "Amount", "Category", "Date", "Payment", "Description");
    print_separator();
}

void print_expense_row(const Expense *e) {
    printf("%-5d %-12.2f %-14s %-12s %-12s %-25s\n",
           e->id, e->amount, e->category, e->date,
           e->payment_method, e->description);
}

/* ------------------------------------------------------------
 * add_expense
 * Collects and validates all fields for a new expense, assigns
 * it a unique auto-incrementing ID, appends it to the in-memory
 * array, and persists the whole array to disk.
 * ------------------------------------------------------------ */
void add_expense(void) {
    Expense e;
    char buffer[MAX_DESC_LEN];

    print_separator();
    printf("ADD NEW EXPENSE\n");
    print_separator();

    if (expense_count >= MAX_EXPENSES) {
        printf("  [!] Cannot add more expenses. Maximum capacity (%d) reached.\n",
               MAX_EXPENSES);
        press_enter_to_continue();
        return;
    }

    /* --- Amount --- */
    e.amount = read_double_positive("Enter amount: ");

    /* --- Category (menu-driven so it is always valid) --- */
    choose_category(e.category);

    /* --- Date --- */
    while (1) {
        read_line("Enter date (YYYY-MM-DD): ", buffer, sizeof(buffer));
        if (is_valid_date(buffer)) {
            strncpy(e.date, buffer, MAX_DATE_LEN - 1);
            e.date[MAX_DATE_LEN - 1] = '\0';
            break;
        }
        printf("  [!] Invalid date. Use format YYYY-MM-DD (e.g. 2026-08-15).\n");
    }

    /* --- Description --- */
    read_line("Enter description: ", buffer, sizeof(buffer));
    if (buffer[0] == '\0') {
        strcpy(buffer, "(no description)");
    }
    strncpy(e.description, buffer, MAX_DESC_LEN - 1);
    e.description[MAX_DESC_LEN - 1] = '\0';

    /* --- Payment method --- */
    while (1) {
        read_line("Enter payment method (Cash/Card/Mobile/Bank/Other): ",
                   buffer, sizeof(buffer));
        if (buffer[0] != '\0') {
            strncpy(e.payment_method, buffer, MAX_PAYMENT_LEN - 1);
            e.payment_method[MAX_PAYMENT_LEN - 1] = '\0';
            break;
        }
        printf("  [!] Payment method cannot be empty.\n");
    }

    /* --- Assign unique ID (duplicate prevention by design) --- */
    e.id = next_expense_id++;
    e.active = 1;

    expenses[expense_count] = e;
    expense_count++;

    if (save_expenses_to_file()) {
        printf("\n[OK] Expense added successfully with ID %d.\n", e.id);
    } else {
        printf("\n[!] Expense added in memory, but saving to file FAILED.\n");
    }
    press_enter_to_continue();
}

/* ------------------------------------------------------------
 * view_expenses
 * Prints every active expense in a clean table plus a summary
 * of count and total spending.
 * ------------------------------------------------------------ */
void view_expenses(void) {
    int i;
    int shown = 0;

    print_separator();
    printf("ALL EXPENSES\n");
    print_separator();

    if (count_active_expenses() == 0) {
        printf("No expenses recorded yet.\n");
        press_enter_to_continue();
        return;
    }

    print_table_header();
    for (i = 0; i < expense_count; i++) {
        if (expenses[i].active) {
            print_expense_row(&expenses[i]);
            shown++;
        }
    }
    print_separator();
    printf("Total expenses: %d\n", shown);
    printf("Total spending: %.2f\n", sum_active_expenses());
    press_enter_to_continue();
}

/* ------------------------------------------------------------
 * edit_expense
 * Lets the user modify any field of an existing expense,
 * identified by ID. Leaving a field blank keeps the old value
 * (for text fields); numeric/date fields re-prompt on blank too
 * unless the user explicitly types 'skip'.
 * ------------------------------------------------------------ */
void edit_expense(void) {
    int id, index;
    char buffer[MAX_DESC_LEN];
    int choice;

    print_separator();
    printf("EDIT EXPENSE\n");
    print_separator();

    if (count_active_expenses() == 0) {
        printf("No expenses to edit.\n");
        press_enter_to_continue();
        return;
    }

    id = read_int("Enter expense ID to edit: ");
    index = find_expense_index_by_id(id);
    if (index == -1) {
        printf("  [!] No active expense found with ID %d.\n", id);
        press_enter_to_continue();
        return;
    }

    printf("\nCurrent details:\n");
    print_table_header();
    print_expense_row(&expenses[index]);

    printf("\nWhat would you like to edit?\n");
    printf("  1. Amount\n  2. Category\n  3. Date\n");
    printf("  4. Description\n  5. Payment Method\n  6. All fields\n  0. Cancel\n");
    choice = read_int_in_range("Choose an option: ", 0, 6);

    if (choice == 0) {
        printf("Edit cancelled.\n");
        press_enter_to_continue();
        return;
    }

    if (choice == 1 || choice == 6) {
        expenses[index].amount = read_double_positive("Enter new amount: ");
    }
    if (choice == 2 || choice == 6) {
        choose_category(expenses[index].category);
    }
    if (choice == 3 || choice == 6) {
        while (1) {
            read_line("Enter new date (YYYY-MM-DD): ", buffer, sizeof(buffer));
            if (is_valid_date(buffer)) {
                strncpy(expenses[index].date, buffer, MAX_DATE_LEN - 1);
                expenses[index].date[MAX_DATE_LEN - 1] = '\0';
                break;
            }
            printf("  [!] Invalid date. Use format YYYY-MM-DD.\n");
        }
    }
    if (choice == 4 || choice == 6) {
        read_line("Enter new description: ", buffer, sizeof(buffer));
        if (buffer[0] != '\0') {
            strncpy(expenses[index].description, buffer, MAX_DESC_LEN - 1);
            expenses[index].description[MAX_DESC_LEN - 1] = '\0';
        }
    }
    if (choice == 5 || choice == 6) {
        read_line("Enter new payment method: ", buffer, sizeof(buffer));
        if (buffer[0] != '\0') {
            strncpy(expenses[index].payment_method, buffer, MAX_PAYMENT_LEN - 1);
            expenses[index].payment_method[MAX_PAYMENT_LEN - 1] = '\0';
        }
    }

    if (save_expenses_to_file()) {
        printf("\n[OK] Expense %d updated successfully.\n", id);
    } else {
        printf("\n[!] Updated in memory, but saving to file FAILED.\n");
    }
    press_enter_to_continue();
}

/* ------------------------------------------------------------
 * delete_expense
 * Deletes an expense by ID after explicit confirmation. Uses a
 * "tombstone" (active = 0) rather than shifting the array, which
 * keeps IDs stable for any other in-flight references.
 * ------------------------------------------------------------ */
void delete_expense(void) {
    int id, index;
    char confirm[16];

    print_separator();
    printf("DELETE EXPENSE\n");
    print_separator();

    if (count_active_expenses() == 0) {
        printf("No expenses to delete.\n");
        press_enter_to_continue();
        return;
    }

    id = read_int("Enter expense ID to delete: ");
    index = find_expense_index_by_id(id);
    if (index == -1) {
        printf("  [!] No active expense found with ID %d.\n", id);
        press_enter_to_continue();
        return;
    }

    printf("\nExpense to delete:\n");
    print_table_header();
    print_expense_row(&expenses[index]);

    read_line("\nAre you sure you want to delete this expense? (yes/no): ",
               confirm, sizeof(confirm));

    if (strcmp(confirm, "yes") == 0 || strcmp(confirm, "y") == 0 ||
        strcmp(confirm, "Yes") == 0 || strcmp(confirm, "Y") == 0) {
        expenses[index].active = 0;
        if (save_expenses_to_file()) {
            printf("\n[OK] Expense %d deleted successfully.\n", id);
        } else {
            printf("\n[!] Deleted in memory, but saving to file FAILED.\n");
        }
    } else {
        printf("\nDeletion cancelled.\n");
    }
    press_enter_to_continue();
}


/* ================= from file_manager.c ================= */
/* ============================================================
 * file_manager.c
 * Implements all disk I/O: expense binary file format, budget
 * file, single-user credential file, backups and CSV export.
 *
 * FILE FORMAT (data/expenses.dat)
 * --------------------------------
 * [int]      expense_count   -> number of records that follow
 * [int]      next_expense_id -> next ID to assign
 * [Expense]  record[0..expense_count-1]  (raw struct fwrite)
 *
 * Using fixed-size binary records keeps load/save O(n) and simple,
 * while still using standard C file I/O (fopen/fread/fwrite/fclose)
 * as required.
 * ============================================================ */


/* ------------------------------------------------------------
 * load_expenses_from_file
 * Loads the expense array + counters from DATA_FILE. If the file
 * does not exist yet (first run), this is not an error - we just
 * start with an empty list.
 * ------------------------------------------------------------ */
int load_expenses_from_file(void) {
    FILE *fp = fopen(DATA_FILE, "rb");
    if (fp == NULL) {
        /* No data file yet - fresh start. */
        expense_count = 0;
        next_expense_id = 1;
        return 1;
    }

    if (fread(&expense_count, sizeof(int), 1, fp) != 1) {
        fclose(fp);
        expense_count = 0;
        next_expense_id = 1;
        return 0;
    }
    if (fread(&next_expense_id, sizeof(int), 1, fp) != 1) {
        fclose(fp);
        expense_count = 0;
        next_expense_id = 1;
        return 0;
    }

    if (expense_count < 0 || expense_count > MAX_EXPENSES) {
        printf("  [!] Warning: data file appears corrupted. Starting fresh.\n");
        fclose(fp);
        expense_count = 0;
        next_expense_id = 1;
        return 0;
    }

    if (expense_count > 0) {
        size_t read_n = fread(expenses, sizeof(Expense), (size_t)expense_count, fp);
        if ((int)read_n != expense_count) {
            printf("  [!] Warning: data file truncated. Loaded %d of %d records.\n",
                   (int)read_n, expense_count);
            expense_count = (int)read_n;
        }
    }

    fclose(fp);
    return 1;
}

/* ------------------------------------------------------------
 * save_expenses_to_file
 * Writes the counters + full expense array to DATA_FILE.
 * Writes to a temp file first, then renames, to avoid corrupting
 * existing data if the program is interrupted mid-write.
 * ------------------------------------------------------------ */
int save_expenses_to_file(void) {
    ensure_data_directories();
    const char *tmp_path = "data/expenses.tmp";
    FILE *fp = fopen(tmp_path, "wb");
    if (fp == NULL) {
        printf("  [!] Error: could not open data file for writing.\n");
        return 0;
    }

    if (fwrite(&expense_count, sizeof(int), 1, fp) != 1 ||
        fwrite(&next_expense_id, sizeof(int), 1, fp) != 1) {
        fclose(fp);
        remove(tmp_path);
        return 0;
    }

    if (expense_count > 0) {
        size_t written = fwrite(expenses, sizeof(Expense), (size_t)expense_count, fp);
        if ((int)written != expense_count) {
            fclose(fp);
            remove(tmp_path);
            return 0;
        }
    }

    fclose(fp);

    /* Replace the real data file without deleting it first.
       On POSIX rename() replaces atomically; on Windows remove first
       because rename() cannot replace an existing file. */
#ifdef _WIN32
    remove(DATA_FILE);
#endif
    if (rename(tmp_path, DATA_FILE) != 0) {
        printf("  [!] Error: could not finalize data file save.\n");
        return 0;
    }
    return 1;
}

/* ------------------------------------------------------------
 * backup_data
 * Copies the current data file to BACKUP_FILE byte-for-byte.
 * ------------------------------------------------------------ */
void backup_data(void) {
    ensure_data_directories();
    FILE *src, *dst;
    char buf[4096];
    size_t n;

    /* Make sure the on-disk file matches memory before backing up */
    if (!save_expenses_to_file()) {
        printf("  [!] Could not save current data before backup.\n");
        return;
    }

    src = fopen(DATA_FILE, "rb");
    if (src == NULL) {
        printf("  [!] No data file found to back up.\n");
        return;
    }
    dst = fopen(BACKUP_FILE, "wb");
    if (dst == NULL) {
        printf("  [!] Could not create backup file.\n");
        fclose(src);
        return;
    }

    while ((n = fread(buf, 1, sizeof(buf), src)) > 0) {
        fwrite(buf, 1, n, dst);
    }

    fclose(src);
    fclose(dst);
    printf("[OK] Backup created at %s\n", BACKUP_FILE);
}

/* ------------------------------------------------------------
 * restore_from_backup
 * Overwrites the live data file with the backup, then reloads
 * the in-memory array from it.
 * ------------------------------------------------------------ */
int restore_from_backup(void) {
    ensure_data_directories();
    FILE *src, *dst;
    char buf[4096];
    size_t n;

    src = fopen(BACKUP_FILE, "rb");
    if (src == NULL) {
        printf("  [!] No backup file found.\n");
        return 0;
    }
    dst = fopen(DATA_FILE, "wb");
    if (dst == NULL) {
        printf("  [!] Could not open data file for restore.\n");
        fclose(src);
        return 0;
    }

    while ((n = fread(buf, 1, sizeof(buf), src)) > 0) {
        fwrite(buf, 1, n, dst);
    }

    fclose(src);
    fclose(dst);

    if (!load_expenses_from_file()) {
        printf("  [!] Backup restore completed, but the restored data is invalid.\n");
        return 0;
    }
    printf("[OK] Data restored from backup.\n");
    return 1;
}

/* ------------------------------------------------------------
 * export_report_csv
 * Writes all active expenses as a CSV file into reports/.
 * ------------------------------------------------------------ */
void export_report_csv(void) {
    ensure_data_directories();
    FILE *fp;
    int i;
    char filename[64];

    strcpy(filename, "reports/expense_report.csv");

    fp = fopen(filename, "w");
    if (fp == NULL) {
        printf("  [!] Could not create report file. Does 'reports/' folder exist?\n");
        return;
    }

    fprintf(fp, "ID,Amount,Category,Date,PaymentMethod,Description\n");
    for (i = 0; i < expense_count; i++) {
        if (expenses[i].active) {
            /* Write a valid CSV row. Quotes inside the description
               must be doubled according to CSV rules. */
            char escaped_desc[MAX_DESC_LEN * 2];
            size_t di = 0, ei = 0;
            while (expenses[i].description[di] != '\0' &&
                   ei < sizeof(escaped_desc) - 2) {
                if (expenses[i].description[di] == '"') {
                    escaped_desc[ei++] = '"';
                    escaped_desc[ei++] = '"';
                } else {
                    escaped_desc[ei++] = expenses[i].description[di];
                }
                di++;
            }
            escaped_desc[ei] = '\0';

            fprintf(fp, "%d,%.2f,%s,%s,%s,\"%s\"\n",
                    expenses[i].id, expenses[i].amount, expenses[i].category,
                    expenses[i].date, expenses[i].payment_method,
                    escaped_desc);
        }
    }
    fclose(fp);
    printf("[OK] Report exported to %s\n", filename);
}

/* ------------------------------------------------------------
 * Budget persistence
 * A tiny text file storing a single double value.
 * ------------------------------------------------------------ */
double load_budget(void) {
    FILE *fp = fopen(BUDGET_FILE, "r");
    double budget = 0.0;
    if (fp == NULL) {
        return 0.0; /* no budget set yet */
    }
    if (fscanf(fp, "%lf", &budget) != 1) {
        budget = 0.0;
    }
    fclose(fp);
    return budget;
}

void save_budget(double budget) {
    FILE *fp = fopen(BUDGET_FILE, "w");
    if (fp == NULL) {
        printf("  [!] Could not save budget to file.\n");
        return;
    }
    fprintf(fp, "%.2f\n", budget);
    fclose(fp);
}

/* ------------------------------------------------------------
 * User credential persistence (single local user)
 * Stores "username\npassword_hash\n" as plain text lines.
 * The password is never stored in plain text (see utils/main
 * hashing in auth flow within main.c).
 * ------------------------------------------------------------ */
int user_exists(void) {
    FILE *fp = fopen(USER_FILE, "r");
    if (fp == NULL) return 0;
    fclose(fp);
    return 1;
}

int load_user(char *username_out, char *password_hash_out) {
    FILE *fp = fopen(USER_FILE, "r");
    if (fp == NULL) return 0;

    if (fgets(username_out, 64, fp) == NULL) { fclose(fp); return 0; }
    if (fgets(password_hash_out, 64, fp) == NULL) { fclose(fp); return 0; }

    trim_newline(username_out);
    trim_newline(password_hash_out);

    fclose(fp);
    return 1;
}

void save_user(const char *username, const char *password_hash) {
    FILE *fp = fopen(USER_FILE, "w");
    if (fp == NULL) {
        printf("  [!] Could not save user credentials.\n");
        return;
    }
    fprintf(fp, "%s\n%s\n", username, password_hash);
    fclose(fp);
}


/* ================= from statistics.c ================= */
/* ============================================================
 * statistics.c
 * Implements aggregate statistics, category/monthly breakdowns,
 * budget tracking with overspend warnings, and report generation
 * (on-screen + CSV export via file_manager).
 * ============================================================ */


/* ------------------------------------------------------------
 * show_statistics
 * Prints total spending, average, highest, lowest, category-wise
 * spending, and month-wise spending.
 * ------------------------------------------------------------ */
void show_statistics(void) {
    int i, count;
    double total, average, highest, lowest;
    int highest_idx = -1, lowest_idx = -1;

    print_separator();
    printf("EXPENSE STATISTICS\n");
    print_separator();

    count = count_active_expenses();
    if (count == 0) {
        printf("No expenses recorded yet.\n");
        press_enter_to_continue();
        return;
    }

    total = sum_active_expenses();
    average = total / count;

    highest = -1.0;
    lowest = -1.0;
    for (i = 0; i < expense_count; i++) {
        if (!expenses[i].active) continue;
        if (highest_idx == -1 || expenses[i].amount > highest) {
            highest = expenses[i].amount;
            highest_idx = i;
        }
        if (lowest_idx == -1 || expenses[i].amount < lowest) {
            lowest = expenses[i].amount;
            lowest_idx = i;
        }
    }

    printf("Total number of expenses : %d\n", count);
    printf("Total spending           : %.2f\n", total);
    printf("Average expense          : %.2f\n", average);
    printf("Highest expense          : %.2f  (ID %d, %s)\n",
           highest, expenses[highest_idx].id, expenses[highest_idx].category);
    printf("Lowest expense           : %.2f  (ID %d, %s)\n",
           lowest, expenses[lowest_idx].id, expenses[lowest_idx].category);

    /* ---- Category-wise spending ---- */
    printf("\nCategory-wise spending:\n");
    print_separator();
    for (i = 0; i < CATEGORY_COUNT; i++) {
        double cat_total = 0.0;
        int cat_count = 0;
        int j;
        for (j = 0; j < expense_count; j++) {
            if (expenses[j].active && strcmp(expenses[j].category, CATEGORY_LIST[i]) == 0) {
                cat_total += expenses[j].amount;
                cat_count++;
            }
        }
        if (cat_count > 0) {
            printf("  %-14s : %-10.2f (%d expense(s))\n",
                   CATEGORY_LIST[i], cat_total, cat_count);
        }
    }

    /* ---- Monthly spending (grouped by YYYY-MM prefix of date) ---- */
    printf("\nMonthly spending:\n");
    print_separator();
    {
        char seen_months[50][8];
        int seen_count = 0;
        int m;
        for (i = 0; i < expense_count; i++) {
            if (!expenses[i].active) continue;
            char month[8];
            strncpy(month, expenses[i].date, 7);
            month[7] = '\0';

            int already_seen = 0;
            for (m = 0; m < seen_count; m++) {
                if (strcmp(seen_months[m], month) == 0) { already_seen = 1; break; }
            }
            if (already_seen || seen_count >= 50) continue;
            strcpy(seen_months[seen_count], month);
            seen_count++;

            double month_total = 0.0;
            int month_count = 0;
            int j;
            for (j = 0; j < expense_count; j++) {
                if (expenses[j].active) {
                    char jmonth[8];
                    strncpy(jmonth, expenses[j].date, 7);
                    jmonth[7] = '\0';
                    if (strcmp(jmonth, month) == 0) {
                        month_total += expenses[j].amount;
                        month_count++;
                    }
                }
            }
            printf("  %-10s : %-10.2f (%d expense(s))\n", month, month_total, month_count);
        }
    }

    press_enter_to_continue();
}

/* ------------------------------------------------------------
 * budget_menu
 * Lets the user view, set, or clear a monthly budget limit.
 * The budget is a simple overall spending ceiling stored on disk.
 * ------------------------------------------------------------ */
void budget_menu(void) {
    double current_budget = load_budget();
    int choice;

    print_separator();
    printf("BUDGET MANAGEMENT\n");
    print_separator();

    if (current_budget > 0.0) {
        printf("Current budget: %.2f\n", current_budget);
    } else {
        printf("No budget currently set.\n");
    }

    printf("\n1. Set / Update Budget\n");
    printf("2. Clear Budget\n");
    printf("0. Back to main menu\n");
    choice = read_int_in_range("Enter choice: ", 0, 2);

    if (choice == 1) {
        double new_budget = read_double_positive("Enter new budget amount: ");
        save_budget(new_budget);
        printf("\n[OK] Budget set to %.2f\n", new_budget);
    } else if (choice == 2) {
        save_budget(0.0);
        printf("\n[OK] Budget cleared.\n");
    }

    check_budget_warning();
    press_enter_to_continue();
}

/* ------------------------------------------------------------
 * check_budget_warning
 * If a budget is set and total spending exceeds it, prints a
 * warning. Called after adding an expense and from the budget
 * menu so the user always sees their status.
 * ------------------------------------------------------------ */
void check_budget_warning(void) {
    double budget = load_budget();
    double total;

    if (budget <= 0.0) return; /* no budget set */

    total = sum_active_expenses();
    if (total > budget) {
        printf("\n*** BUDGET WARNING ***\n");
        printf("Total spending (%.2f) has EXCEEDED your budget (%.2f) by %.2f!\n",
               total, budget, total - budget);
    } else {
        double remaining = budget - total;
        printf("\nBudget status: %.2f spent of %.2f (%.2f remaining).\n",
               total, budget, remaining);
    }
}

/* ------------------------------------------------------------
 * generate_report_menu
 * Presents an on-screen monthly report and category summary,
 * and offers to export it to CSV via file_manager.
 * ------------------------------------------------------------ */
void generate_report_menu(void) {
    print_separator();
    printf("GENERATE REPORT\n");
    print_separator();

    if (count_active_expenses() == 0) {
        printf("No expenses recorded yet - nothing to report.\n");
        press_enter_to_continue();
        return;
    }

    /* Reuse the statistics view, which already includes the
       monthly and category-wise breakdown required for reports. */
    show_statistics_body_for_report();

    {
        char answer[16];
        read_line("\nExport this report to CSV file? (yes/no): ", answer, sizeof(answer));
        if (strcmp(answer, "yes") == 0 || strcmp(answer, "y") == 0) {
            export_report_csv();
        }
    }
    press_enter_to_continue();
}

/* ------------------------------------------------------------
 * show_statistics_body_for_report
 * Small internal helper that prints category + monthly summaries
 * without the "press enter" pause, so generate_report_menu can
 * control the flow (and later export). Declared static-like via
 * simple reuse: we just call the pieces of logic directly here
 * to avoid duplicating the whole function.
 * ------------------------------------------------------------ */
void show_statistics_body_for_report(void) {
    int i;
    double total = sum_active_expenses();
    int count = count_active_expenses();

    printf("Report generated for %d expense(s), total spending %.2f\n\n", count, total);

    printf("Category-wise summary:\n");
    print_separator();
    for (i = 0; i < CATEGORY_COUNT; i++) {
        double cat_total = 0.0;
        int cat_count = 0;
        int j;
        for (j = 0; j < expense_count; j++) {
            if (expenses[j].active && strcmp(expenses[j].category, CATEGORY_LIST[i]) == 0) {
                cat_total += expenses[j].amount;
                cat_count++;
            }
        }
        if (cat_count > 0) {
            printf("  %-14s : %-10.2f (%d expense(s))\n",
                   CATEGORY_LIST[i], cat_total, cat_count);
        }
    }
}


/* ================= from search.c ================= */
/* ============================================================
 * search.c
 * Implements every search variant (by ID, category, date,
 * amount range, keyword) and the in-place sorting menu
 * (by amount, date, category, ID) using simple, readable
 * algorithms (linear search, insertion sort).
 * ============================================================ */


/* ------------------------------------------------------------
 * search_menu
 * Sub-menu dispatcher for all search types.
 * ------------------------------------------------------------ */
void search_menu(void) {
    int choice;

    print_separator();
    printf("SEARCH EXPENSES\n");
    print_separator();
    printf("1. Search by ID\n");
    printf("2. Search by Category\n");
    printf("3. Search by Date\n");
    printf("4. Search by Amount Range\n");
    printf("5. Search by Keyword\n");
    printf("0. Back to main menu\n");

    choice = read_int_in_range("Enter choice: ", 0, 5);

    switch (choice) {
        case 1: search_by_id(); break;
        case 2: search_by_category(); break;
        case 3: search_by_date(); break;
        case 4: search_by_amount_range(); break;
        case 5: search_by_keyword(); break;
        case 0: default: return;
    }
}

/* ------------------------------------------------------------
 * search_by_id
 * ------------------------------------------------------------ */
void search_by_id(void) {
    int id, index;

    id = read_int("Enter expense ID: ");
    index = find_expense_index_by_id(id);

    if (index == -1) {
        printf("\nNo active expense found with ID %d.\n", id);
    } else {
        printf("\n");
        print_table_header();
        print_expense_row(&expenses[index]);
    }
    press_enter_to_continue();
}

/* ------------------------------------------------------------
 * search_by_category
 * ------------------------------------------------------------ */
void search_by_category(void) {
    char category[MAX_CATEGORY_LEN];
    int i, found = 0;
    double total = 0.0;

    choose_category(category);

    printf("\n");
    print_table_header();
    for (i = 0; i < expense_count; i++) {
        if (expenses[i].active && strcmp(expenses[i].category, category) == 0) {
            print_expense_row(&expenses[i]);
            total += expenses[i].amount;
            found++;
        }
    }
    print_separator();
    if (found == 0) {
        printf("No expenses found in category '%s'.\n", category);
    } else {
        printf("Found %d expense(s). Subtotal: %.2f\n", found, total);
    }
    press_enter_to_continue();
}

/* ------------------------------------------------------------
 * search_by_date
 * ------------------------------------------------------------ */
void search_by_date(void) {
    char date[MAX_DATE_LEN];
    int i, found = 0;
    double total = 0.0;

    while (1) {
        read_line("Enter date to search (YYYY-MM-DD): ", date, sizeof(date));
        if (is_valid_date(date)) break;
        printf("  [!] Invalid date format.\n");
    }

    printf("\n");
    print_table_header();
    for (i = 0; i < expense_count; i++) {
        if (expenses[i].active && strcmp(expenses[i].date, date) == 0) {
            print_expense_row(&expenses[i]);
            total += expenses[i].amount;
            found++;
        }
    }
    print_separator();
    if (found == 0) {
        printf("No expenses found on %s.\n", date);
    } else {
        printf("Found %d expense(s). Subtotal: %.2f\n", found, total);
    }
    press_enter_to_continue();
}

/* ------------------------------------------------------------
 * search_by_amount_range
 * ------------------------------------------------------------ */
void search_by_amount_range(void) {
    double min_amt, max_amt;
    int i, found = 0;

    min_amt = read_double_positive("Enter minimum amount: ");
    while (1) {
        max_amt = read_double_positive("Enter maximum amount: ");
        if (max_amt >= min_amt) break;
        printf("  [!] Maximum must be greater than or equal to minimum (%.2f).\n", min_amt);
    }

    printf("\n");
    print_table_header();
    for (i = 0; i < expense_count; i++) {
        if (expenses[i].active &&
            expenses[i].amount >= min_amt && expenses[i].amount <= max_amt) {
            print_expense_row(&expenses[i]);
            found++;
        }
    }
    print_separator();
    printf("Found %d expense(s) between %.2f and %.2f.\n", found, min_amt, max_amt);
    press_enter_to_continue();
}

/* ------------------------------------------------------------
 * search_by_keyword
 * Case-insensitive substring match against description,
 * category, and payment method.
 * ------------------------------------------------------------ */
void search_by_keyword(void) {
    char keyword[MAX_DESC_LEN];
    int i, found = 0;

    read_line("Enter keyword: ", keyword, sizeof(keyword));
    if (keyword[0] == '\0') {
        printf("  [!] Keyword cannot be empty.\n");
        press_enter_to_continue();
        return;
    }

    printf("\n");
    print_table_header();
    for (i = 0; i < expense_count; i++) {
        if (!expenses[i].active) continue;
        if (str_contains_ci(expenses[i].description, keyword) ||
            str_contains_ci(expenses[i].category, keyword) ||
            str_contains_ci(expenses[i].payment_method, keyword)) {
            print_expense_row(&expenses[i]);
            found++;
        }
    }
    print_separator();
    printf("Found %d expense(s) matching \"%s\".\n", found, keyword);
    press_enter_to_continue();
}

/* ------------------------------------------------------------
 * Sorting
 * Uses a simple, well-understood insertion sort over the active
 * expenses. We sort a temporary index array rather than the raw
 * `expenses` array so IDs / positions in the master array remain
 * stable for other operations (edit/delete by id).
 * ------------------------------------------------------------ */
static int compare_by_amount(const Expense *a, const Expense *b) {
    if (a->amount < b->amount) return -1;
    if (a->amount > b->amount) return 1;
    return 0;
}
static int compare_by_date(const Expense *a, const Expense *b) {
    return strcmp(a->date, b->date);
}
static int compare_by_category(const Expense *a, const Expense *b) {
    return strcmp(a->category, b->category);
}
static int compare_by_id(const Expense *a, const Expense *b) {
    return a->id - b->id;
}

static void sort_and_print(int (*cmp)(const Expense *, const Expense *), const char *label) {
    int indices[MAX_EXPENSES];
    int n = 0;
    int i, j, key;

    for (i = 0; i < expense_count; i++) {
        if (expenses[i].active) indices[n++] = i;
    }

    /* Insertion sort on the index array */
    for (i = 1; i < n; i++) {
        key = indices[i];
        j = i - 1;
        while (j >= 0 && cmp(&expenses[indices[j]], &expenses[key]) > 0) {
            indices[j + 1] = indices[j];
            j--;
        }
        indices[j + 1] = key;
    }

    printf("\nExpenses sorted by %s:\n", label);
    print_table_header();
    for (i = 0; i < n; i++) {
        print_expense_row(&expenses[indices[i]]);
    }
    print_separator();
    printf("%d expense(s) shown.\n", n);
}

/* ------------------------------------------------------------
 * sort_menu
 * Lets the user choose a sort key; the underlying data array is
 * not reordered (avoids invalidating any cached indices) - only
 * the displayed view is sorted.
 * ------------------------------------------------------------ */
void sort_menu(void) {
    int choice;

    print_separator();
    printf("SORT EXPENSES\n");
    print_separator();

    if (count_active_expenses() == 0) {
        printf("No expenses to sort.\n");
        press_enter_to_continue();
        return;
    }

    printf("1. Sort by Amount\n");
    printf("2. Sort by Date\n");
    printf("3. Sort by Category\n");
    printf("4. Sort by ID\n");
    printf("0. Back to main menu\n");

    choice = read_int_in_range("Enter choice: ", 0, 4);

    switch (choice) {
        case 1: sort_and_print(compare_by_amount, "Amount"); break;
        case 2: sort_and_print(compare_by_date, "Date"); break;
        case 3: sort_and_print(compare_by_category, "Category"); break;
        case 4: sort_and_print(compare_by_id, "ID"); break;
        case 0: default: return;
    }
    press_enter_to_continue();
}


/* ================= from utils.c ================= */
/* ============================================================
 * utils.c
 * Implementation of general-purpose helper functions.
 * ============================================================ */


/* ------------------------------------------------------------
 * handle_eof_and_exit
 * If stdin has been closed (EOF, e.g. Ctrl+D or a piped script
 * running out of input), looping and re-prompting forever would
 * hang the program. Instead we save whatever data is in memory
 * and exit cleanly - this is the "must not crash on unexpected
 * input" requirement applied to a closed input stream.
 * ------------------------------------------------------------ */
static void ensure_data_directories(void) {
#ifdef _WIN32
    (void)system("if not exist data mkdir data");
    (void)system("if not exist reports mkdir reports");
#else
    (void)system("mkdir -p data reports");
#endif
}

static void handle_eof_and_exit(void) {
    printf("\n\n[!] End of input detected. Saving data and exiting.\n");
    save_expenses_to_file();
    exit(EXIT_SUCCESS);
}

/* ------------------------------------------------------------
 * clear_input_buffer
 * Flushes any leftover characters (including a bad token and
 * the trailing newline) from stdin so the next read starts clean.
 * ------------------------------------------------------------ */
void clear_input_buffer(void) {
    int c;
    while ((c = getchar()) != '\n' && c != EOF) {
        /* discard */
    }
}

/* ------------------------------------------------------------
 * trim_newline
 * Removes a trailing '\n' (and '\r' for safety) left by fgets.
 * ------------------------------------------------------------ */
void trim_newline(char *s) {
    size_t len = strlen(s);
    while (len > 0 && (s[len - 1] == '\n' || s[len - 1] == '\r')) {
        s[len - 1] = '\0';
        len--;
    }
}

/* ------------------------------------------------------------
 * read_line
 * Prompts the user and reads a line of text safely with fgets,
 * guaranteeing no buffer overflow regardless of input length.
 * ------------------------------------------------------------ */
void read_line(const char *prompt, char *buffer, int size) {
    if (prompt != NULL) {
        printf("%s", prompt);
    }
    if (fgets(buffer, size, stdin) == NULL) {
        if (feof(stdin)) {
            handle_eof_and_exit();
        }
        buffer[0] = '\0';
        return;
    }
    /* If the line was too long, fgets left the rest in stdin -
       flush it so it doesn't corrupt the next read. */
    if (strchr(buffer, '\n') == NULL) {
        clear_input_buffer();
    }
    trim_newline(buffer);
}

/* ------------------------------------------------------------
 * read_int
 * Reads an integer safely. Reprompts on non-numeric input.
 * ------------------------------------------------------------ */
int read_int(const char *prompt) {
    char line[64];
    int value;
    char extra;

    while (1) {
        read_line(prompt, line, sizeof(line));
        if (line[0] == '\0') {
            printf("  [!] Input cannot be empty. Please try again.\n");
            continue;
        }
        /* sscanf with a trailing %c catches trailing garbage like "12abc" */
        if (sscanf(line, " %d %c", &value, &extra) == 1) {
            return value;
        }
        printf("  [!] Invalid number. Please enter digits only (e.g. 42).\n");
    }
}

/* ------------------------------------------------------------
 * read_int_in_range
 * Like read_int but keeps asking until the value is within
 * [min, max]. Used heavily for menu selection.
 * ------------------------------------------------------------ */
int read_int_in_range(const char *prompt, int min, int max) {
    int value;
    while (1) {
        value = read_int(prompt);
        if (value >= min && value <= max) {
            return value;
        }
        printf("  [!] Please enter a value between %d and %d.\n", min, max);
    }
}

/* ------------------------------------------------------------
 * read_double_positive
 * Reads a positive floating point amount, rejecting negative
 * numbers, zero, and non-numeric input.
 * ------------------------------------------------------------ */
double read_double_positive(const char *prompt) {
    char line[64];
    double value;
    char extra;

    while (1) {
        read_line(prompt, line, sizeof(line));
        if (line[0] == '\0') {
            printf("  [!] Input cannot be empty. Please try again.\n");
            continue;
        }
        if (sscanf(line, " %lf %c", &value, &extra) == 1) {
            if (value <= 0.0) {
                printf("  [!] Amount must be a positive number greater than 0.\n");
                continue;
            }
            if (value > 1000000000.0) {
                printf("  [!] Amount is unreasonably large. Please re-enter.\n");
                continue;
            }
            return value;
        }
        printf("  [!] Invalid amount. Please enter a number (e.g. 250.50).\n");
    }
}

/* ------------------------------------------------------------
 * is_valid_date
 * Validates a date string of the form YYYY-MM-DD, including a
 * reasonable check of days-per-month (with leap year support).
 * ------------------------------------------------------------ */
int is_valid_date(const char *date) {
    int year, month, day;
    char dash1, dash2;
    int days_in_month[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};

    if (strlen(date) != 10) return 0;

    if (sscanf(date, "%4d%c%2d%c%2d", &year, &dash1, &month, &dash2, &day) != 5) {
        return 0;
    }
    if (dash1 != '-' || dash2 != '-') return 0;
    if (year < 1900 || year > 2100) return 0;
    if (month < 1 || month > 12) return 0;
    if (day < 1) return 0;

    /* leap year check for February */
    int leap = (year % 4 == 0 && year % 100 != 0) || (year % 400 == 0);
    int max_day = days_in_month[month - 1];
    if (month == 2 && leap) max_day = 29;

    if (day > max_day) return 0;

    return 1;
}

/* ------------------------------------------------------------
 * is_valid_category
 * Checks the given string against the fixed CATEGORY_LIST
 * (case-insensitive).
 * ------------------------------------------------------------ */
int is_valid_category(const char *category) {
    char lower_input[MAX_CATEGORY_LEN];
    char lower_cat[MAX_CATEGORY_LEN];
    int i;

    to_lower_str(lower_input, category);
    for (i = 0; i < CATEGORY_COUNT; i++) {
        to_lower_str(lower_cat, CATEGORY_LIST[i]);
        if (strcmp(lower_input, lower_cat) == 0) {
            return 1;
        }
    }
    return 0;
}

/* ------------------------------------------------------------
 * to_lower_str
 * Copies src into dst converting each character to lowercase.
 * dst must be at least as large as src (MAX_CATEGORY_LEN is
 * used as the safe bound throughout this program).
 * ------------------------------------------------------------ */
void to_lower_str(char *dst, const char *src) {
    int i = 0;
    for (; src[i] != '\0' && i < MAX_CATEGORY_LEN - 1; i++) {
        dst[i] = (char)tolower((unsigned char)src[i]);
    }
    dst[i] = '\0';
}

/* ------------------------------------------------------------
 * str_contains_ci
 * Case-insensitive substring search. Returns 1 if 'needle' is
 * found anywhere inside 'haystack'.
 * ------------------------------------------------------------ */
int str_contains_ci(const char *haystack, const char *needle) {
    char h[512], n[512];
    size_t i;

    for (i = 0; i < sizeof(h) - 1 && haystack[i] != '\0'; i++) {
        h[i] = (char)tolower((unsigned char)haystack[i]);
    }
    h[i] = '\0';

    for (i = 0; i < sizeof(n) - 1 && needle[i] != '\0'; i++) {
        n[i] = (char)tolower((unsigned char)needle[i]);
    }
    n[i] = '\0';

    return strstr(h, n) != NULL;
}

/* ------------------------------------------------------------
 * press_enter_to_continue
 * Pauses program flow until the user presses Enter.
 * ------------------------------------------------------------ */
void press_enter_to_continue(void) {
    printf("\nPress ENTER to continue...");
    getchar();
}

/* ------------------------------------------------------------
 * print_separator
 * Prints a horizontal rule used throughout the UI.
 * ------------------------------------------------------------ */
void print_separator(void) {
    printf("--------------------------------------------------------------------------\n");
}

/* ------------------------------------------------------------
 * print_categories_menu
 * Lists all valid categories with numbers for quick selection.
 * ------------------------------------------------------------ */
void print_categories_menu(void) {
    int i;
    printf("\nAvailable Categories:\n");
    for (i = 0; i < CATEGORY_COUNT; i++) {
        printf("  %d. %s\n", i + 1, CATEGORY_LIST[i]);
    }
}

/* ------------------------------------------------------------
 * choose_category
 * Shows the category menu and lets the user pick by number,
 * writing the chosen category name into out_category.
 * ------------------------------------------------------------ */
int choose_category(char *out_category) {
    int choice;
    print_categories_menu();
    choice = read_int_in_range("Choose category number: ", 1, CATEGORY_COUNT);
    strncpy(out_category, CATEGORY_LIST[choice - 1], MAX_CATEGORY_LEN - 1);
    out_category[MAX_CATEGORY_LEN - 1] = '\0';
    return 1;
}


/* ================= from auth.c ================= */
/* ============================================================
 * auth.c
 * Implements a simple single-user login/registration system
 * with masked password entry.
 *
 * NOTE ON PASSWORD MASKING (OS-specific):
 * Standard C has no portable way to read a password without
 * echoing it to the screen. We therefore isolate the one
 * OS-specific piece of code behind #ifdef blocks:
 *   - On Windows: _getch() from <conio.h>
 *   - On POSIX (Linux/macOS): termios.h to temporarily disable
 *     terminal echo.
 * Everything else in this file, and the whole rest of the
 * project, is standard, portable C.
 *
 * NOTE ON "HASHING":
 * This is a learning/demo project, so we use a simple, fast
 * polynomial checksum (djb2-style) to avoid storing the raw
 * password on disk. This is NOT cryptographically secure and
 * should never be used for real-world secret storage.
 * ============================================================ */


#ifdef _WIN32
    #include <conio.h>
#else
    #include <termios.h>
    #include <unistd.h>
#endif

#define MAX_CRED_LEN 64

/* ------------------------------------------------------------
 * read_password_masked
 * Reads a password from the terminal, showing '*' for each
 * character typed instead of the real character.
 * ------------------------------------------------------------ */
static void read_password_masked(const char *prompt, char *buffer, int size) {
    int idx = 0;
    int ch;

    printf("%s", prompt);
    fflush(stdout);

#ifdef _WIN32
    while ((ch = _getch()) != '\r' && ch != '\n') {
        if (ch == '\b') {                 /* backspace */
            if (idx > 0) {
                idx--;
                printf("\b \b");
                fflush(stdout);
            }
            continue;
        }
        if (idx < size - 1 && ch >= 32 && ch <= 126) {
            buffer[idx++] = (char)ch;
            printf("*");
            fflush(stdout);
        }
    }
    buffer[idx] = '\0';
    printf("\n");
#else
    {
        struct termios oldt, newt;
        if (tcgetattr(STDIN_FILENO, &oldt) != 0) {
            /* Fallback: terminal control unavailable, read normally */
            read_line(NULL, buffer, size);
            return;
        }
        newt = oldt;
        newt.c_lflag &= ~(unsigned int)(ECHO | ICANON);
        tcsetattr(STDIN_FILENO, TCSANOW, &newt);

        while (1) {
            ch = getchar();
            if (ch == EOF) {
                tcsetattr(STDIN_FILENO, TCSANOW, &oldt);
                printf("\n\n[!] End of input detected. Exiting.\n");
                exit(EXIT_SUCCESS);
            }
            if (ch == '\n' || ch == '\r') break;
            if (ch == 127 || ch == '\b') {    /* backspace / delete */
                if (idx > 0) {
                    idx--;
                    printf("\b \b");
                    fflush(stdout);
                }
                continue;
            }
            if (idx < size - 1 && ch >= 32 && ch <= 126) {
                buffer[idx++] = (char)ch;
                printf("*");
                fflush(stdout);
            }
        }
        buffer[idx] = '\0';
        printf("\n");

        tcsetattr(STDIN_FILENO, TCSANOW, &oldt);
    }
#endif
}

/* ------------------------------------------------------------
 * simple_hash
 * djb2-style hash producing a printable hex string. Deterministic
 * and fast; adequate for this local, offline demo app.
 * ------------------------------------------------------------ */
static void simple_hash(const char *input, char *hash_out /* size >= 17 */) {
    unsigned long hash = 5381;
    int c;
    const char *p = input;

    while ((c = (unsigned char)*p++) != '\0') {
        hash = ((hash << 5) + hash) + (unsigned long)c; /* hash * 33 + c */
    }
    snprintf(hash_out, 17, "%016lx", hash);
}

/* ------------------------------------------------------------
 * register_new_user
 * First-run flow: create a username and masked password.
 * ------------------------------------------------------------ */
static void register_new_user(void) {
    char username[MAX_CRED_LEN];
    char password[MAX_CRED_LEN];
    char confirm[MAX_CRED_LEN];
    char hash[17];

    printf("\nNo account found. Let's create one.\n");

    while (1) {
        read_line("Choose a username: ", username, sizeof(username));
        if (username[0] != '\0') break;
        printf("  [!] Username cannot be empty.\n");
    }

    while (1) {
        read_password_masked("Choose a password: ", password, sizeof(password));
        if (password[0] == '\0') {
            printf("  [!] Password cannot be empty.\n");
            continue;
        }
        read_password_masked("Confirm password: ", confirm, sizeof(confirm));
        if (strcmp(password, confirm) == 0) break;
        printf("  [!] Passwords do not match. Try again.\n");
    }

    simple_hash(password, hash);
    save_user(username, hash);
    printf("\n[OK] Account created. Welcome, %s!\n", username);
}

/* ------------------------------------------------------------
 * authenticate_user
 * If no user exists yet, registers one. Otherwise prompts for
 * username/password (masked) and checks against the stored hash,
 * allowing up to 3 attempts.
 * ------------------------------------------------------------ */
int authenticate_user(void) {
    char stored_username[MAX_CRED_LEN];
    char stored_hash[MAX_CRED_LEN];
    char input_username[MAX_CRED_LEN];
    char input_password[MAX_CRED_LEN];
    char input_hash[17];
    int attempts;

    if (!user_exists()) {
        register_new_user();
        return 1;
    }

    if (!load_user(stored_username, stored_hash)) {
        printf("  [!] Could not read account data. Creating a new account.\n");
        register_new_user();
        return 1;
    }

    for (attempts = 0; attempts < 3; attempts++) {
        printf("\n--- LOGIN ---\n");
        read_line("Username: ", input_username, sizeof(input_username));
        read_password_masked("Password: ", input_password, sizeof(input_password));

        simple_hash(input_password, input_hash);

        if (strcmp(input_username, stored_username) == 0 &&
            strcmp(input_hash, stored_hash) == 0) {
            printf("\n[OK] Login successful. Welcome back, %s!\n", stored_username);
            return 1;
        }

        printf("  [!] Incorrect username or password. Attempts left: %d\n",
               2 - attempts);
    }

    printf("\nToo many failed attempts. Exiting for security.\n");
    return 0;
}


/* ================= from main.c ================= */
/* ============================================================
 * main.c
 * Personal Expense Tracker - entry point.
 * Handles login, loads persisted data, runs the main menu loop,
 * and dispatches to the appropriate module for each feature.
 * ============================================================ */


/* ---------- Definition of the globals declared in expense.h ---------- */
/* ------------------------------------------------------------
 * print_main_menu
 * ------------------------------------------------------------ */
static void print_main_menu(void) {
    printf("\n");
    print_separator();
    printf("           PERSONAL EXPENSE TRACKER\n");
    print_separator();
    printf(" 1. Add Expense\n");
    printf(" 2. View Expenses\n");
    printf(" 3. Search Expenses\n");
    printf(" 4. Edit Expense\n");
    printf(" 5. Delete Expense\n");
    printf(" 6. Statistics\n");
    printf(" 7. Sort Expenses\n");
    printf(" 8. Budget\n");
    printf(" 9. Generate Report\n");
    printf("10. Backup / Restore Data\n");
    printf("11. Exit\n");
    print_separator();
}

/* ------------------------------------------------------------
 * backup_restore_menu
 * Small sub-menu wrapping the backup/restore functions from
 * file_manager, kept here to avoid a separate module for two
 * short actions.
 * ------------------------------------------------------------ */
static void backup_restore_menu(void) {
    int choice;
    print_separator();
    printf("BACKUP / RESTORE\n");
    print_separator();
    printf("1. Create Backup\n");
    printf("2. Restore From Backup\n");
    printf("0. Back to main menu\n");
    choice = read_int_in_range("Enter choice: ", 0, 2);

    if (choice == 1) {
        backup_data();
    } else if (choice == 2) {
        char confirm[16];
        read_line("This will overwrite current data. Continue? (yes/no): ",
                   confirm, sizeof(confirm));
        if (confirm[0] == 'y' || confirm[0] == 'Y') {
            restore_from_backup();
        } else {
            printf("Restore cancelled.\n");
        }
    }
    press_enter_to_continue();
}

/* ------------------------------------------------------------
 * main
 * ------------------------------------------------------------ */
int main(void) {
    int choice;
    int running = 1;

    printf("========================================\n");
    printf("   WELCOME TO PERSONAL EXPENSE TRACKER\n");
    printf("========================================\n");

    ensure_data_directories();

    if (!authenticate_user()) {
        return EXIT_FAILURE;
    }

    if (!load_expenses_from_file()) {
        printf("  [!] Starting with an empty expense list.\n");
    } else {
        printf("[OK] Loaded %d expense record(s) from disk.\n", expense_count);
    }

    check_budget_warning();

    while (running) {
        print_main_menu();
        choice = read_int_in_range("Enter choice: ", 1, 11);

        switch (choice) {
            case 1:
                add_expense();
                check_budget_warning();
                break;
            case 2:  view_expenses();          break;
            case 3:  search_menu();            break;
            case 4:  edit_expense();           break;
            case 5:  delete_expense();         break;
            case 6:  show_statistics();        break;
            case 7:  sort_menu();              break;
            case 8:  budget_menu();            break;
            case 9:  generate_report_menu();   break;
            case 10: backup_restore_menu();    break;
            case 11:
                printf("\nSaving data before exit...\n");
                if (save_expenses_to_file()) {
                    printf("[OK] Data saved. Goodbye!\n");
                } else {
                    printf("[!] Warning: final save failed.\n");
                }
                running = 0;
                break;
            default:
                printf("Invalid choice.\n");
        }
    }

    return EXIT_SUCCESS;
}

