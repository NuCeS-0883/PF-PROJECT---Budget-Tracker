#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <ctype.h>
#include <unistd.h>
static void sleep_ms(int ms) { usleep(ms * 1000); }
#define USERS_CSV "users.csv"
#define MAX_TXNS 2000
#define MAX_CATS 60
#define MAX_LINE 1024
#define XOR_KEY 0x5A
#define INDENT "       "

#define C_RESET  "\033[0m"
#define C_BOLD   "\033[1m"
#define C_GREEN  "\033[32m"
#define C_YELLOW "\033[33m"
#define C_RED    "\033[31m"
#define C_CYAN   "\033[36m"
#define C_MAGENTA "\033[35m"
#define C_B_GREEN "\033[1;32m"
#define C_B_RED   "\033[1;31m"
#define C_BLUE    "\033[34m"
#define C_B_BLUE  "\033[1;34m"

typedef struct{
    int day, month, year;
    char type[12];
    char category[64];
    double amount;
    char note[192];
    int id;
} Transaction;

static char cur_user[64] = "";
static Transaction txns[MAX_TXNS];
static int txn_count = 0;
static char cats[MAX_CATS][64];
static int cat_count = 0;
static double monthly_budget = 0.0;

void manage_transactions_menu(void);
void manage_categories_menu(void);
void view_summary_menu(void);
void set_budget_menu(void);
void generate_export_report(void);
void settings_menu(void);
void add_transaction_flow_with_month(int m_pref, int y_pref);
static void load_default_categories(void); 
static void cats_path(const char *user, char *out, int sz);
static void save_categories_for_user(const char *username);
static void load_categories_for_user(const char *username);
static void load_transactions_for_user(const char *username);
static void auth_menu(void);


static void print_title_header(const char *s, const char *color){
    printf("%s%s==================================================%s\n", INDENT, C_MAGENTA, C_RESET);
    printf("%s%s%s \t\t%s%s\n", INDENT, C_BOLD, color, s, C_RESET);
    printf("%s%s==================================================%s\n", INDENT, C_MAGENTA, C_RESET);
}
static void print_menu_item(const char *s, const char *color){
    printf("%s%s%s%s\n", INDENT, color, s, C_RESET);
}
static void print_empty_line(void){ 
	printf("\n"); 
}
static void print_header(const char *title){
    system("clear || cls");
    print_title_header(title, C_BOLD C_MAGENTA);
    print_empty_line();
}
static void print_footer(void){ 
	print_empty_line(); 
}
static void wait_enter(void){
    printf("%s%s(Press Enter to continue)%s\n", INDENT, C_CYAN, C_RESET);
    int c; while ((c = getchar()) != '\n' && c != EOF) {} 
    if (c == EOF || c != '\n') { while ((c = getchar()) != '\n' && c != EOF) {} }
}
static void print_error(const char* msg){
    printf("%s%s[ERROR] %s%s\n", INDENT, C_B_RED, msg, C_RESET);
}
static void print_success(const char* msg){
    printf("%s%s[SUCCESS] %s%s\n", INDENT, C_B_GREEN, msg, C_RESET);
}
static void get_input(const char *prompt, char *out, int sz){
    printf("%s%s%s: %s", INDENT, prompt, C_RESET, C_CYAN);
    fflush(stdout);
    if (!fgets(out, sz, stdin)){ 
		out[0] = '\0'; 
		return; 
	}
    out[strcspn(out, "\n")] = 0;
    printf("%s", C_RESET);
}

static void xor_str(char *s){
    for(int i = 0; s[i]; ++i) s[i] ^= XOR_KEY;
}
static int next_txn_id(void){
    int m = 0;
    for(int i = 0; i < txn_count; ++i) if(txns[i].id > m) m = txns[i].id;
    return m + 1;
}
static void txns_path(const char *user, char *out, int sz){
    snprintf(out, sz, "user_%s_txns.csv", user);
}
static void settings_path(const char *user, char *out, int sz){
    snprintf(out, sz, "user_%s_settings.txt", user);
}
static void cats_path(const char *user, char *out, int sz){
    snprintf(out, sz, "user_%s_cats.txt", user);
}
static void save_categories_for_user(const char *username){
    char path[MAX_LINE]; cats_path(username, path, sizeof(path));
    FILE *f = fopen(path, "w");
    if(!f) return;
    for(int i = 0; i < cat_count; ++i){
        fprintf(f, "%s\n", cats[i]);
    }
    fclose(f);
}
static void load_categories_for_user(const char *username){
    char path[MAX_LINE]; cats_path(username, path, sizeof(path));
    FILE *f = fopen(path, "r");
    load_default_categories(); 
    if(!f) return; 
    char line[MAX_LINE];
    while (fgets(line, sizeof(line), f) && cat_count < MAX_CATS){
        line[strcspn(line, "\n")] = 0; 
        int exists = 0;
        for(int i = 0; i < cat_count; ++i){
            if(strcasecmp(cats[i], line) == 0){ 
				exists = 1; 
				break; 
			}
        }
        if(!exists && cat_count < MAX_CATS){
            strncpy(cats[cat_count++], line, sizeof(cats[0])-1);
            cats[cat_count-1][sizeof(cats[0])-1] = '\0';
        }
    }
    fclose(f);
}
static int is_valid_date(const char *d){
    int dd, mm, yy;
    if(sscanf(d, "%d/%d/%d", &dd, &mm, &yy) != 3) return 0;
    if (mm < 1 || mm > 12) return 0;
    if (dd < 1 || dd > 31) return 0;
    if (yy < 1900 || yy > 9999) return 0;
    return 1;
}
static void load_default_categories(void){
    const char *d[] = {"Salary","Business","Other Income","Grocery","Utilities","Transport","Dining & Food","Shopping","Healthcare","Others"};
    cat_count = 0;
    for (size_t i = 0; i < sizeof(d)/sizeof(d[0]) && cat_count < MAX_CATS; ++i){
        strncpy(cats[cat_count++], d[i], sizeof(cats[0])-1);
        cats[cat_count-1][sizeof(cats[0])-1] = '\0';
    }
}
static void add_category_session(const char *name){
    for(int i = 0; i < cat_count; ++i){
        if(strcasecmp(cats[i], name) == 0) return;
    }
    if(cat_count < MAX_CATS){
        strncpy(cats[cat_count++], name, sizeof(cats[0])-1);
        cats[cat_count-1][sizeof(cats[0])-1] = '\0';
    }
}
static void welcome_animation(const char *username_display){
    print_header("Personal Budget Tracker");
    if (username_display && username_display[0]){
        char hello[128]; snprintf(hello, sizeof(hello), "\t\t Hello, %s", username_display);
        printf("%s%s\t%s\n", INDENT, C_CYAN, hello, C_RESET);
    } 
	else{
        printf("%s%s\t\t\t  Hello, User%s\n", INDENT, C_CYAN, C_RESET);
    }
    print_empty_line();
    int bar_width = 40;
    printf("  %sLoading: [", INDENT);
    for(int i = 0; i <= bar_width/2; ++i){
        printf("\r\t%sLoading: [", INDENT);
        for(int j = 0; j < i; ++j) printf("%s#%s", C_CYAN, C_RESET);
        for(int j = i; j < bar_width/2; ++j) printf("-");
        printf("]");
        fflush(stdout);
        sleep_ms(30);
    }
    printf("\n");
    sleep_ms(150);
    print_footer();
}
static int verify_user_file(const char *username, const char *password){
    FILE *f = fopen(USERS_CSV, "r");
    if(!f) return 0;
    char line[MAX_LINE]; 
	int ok = 0;
    while(fgets(line, sizeof(line), f)){
        char u[64], penc[128];
        if(sscanf(line, "%63[^,],%127[^\n]", u, penc) == 2){
            if(strcmp(u, username) == 0){
                char dec[128]; 
				strncpy(dec, penc, sizeof(dec)-1); 
				dec[sizeof(dec)-1]='\0'; xor_str(dec);
                if(strcmp(dec, password) == 0) ok = 1;
                break;
            }
        }
    }
    fclose(f); return ok;
}
static int user_exists(const char *username){
    FILE *f = fopen(USERS_CSV, "r");
    if(!f) return 0;
    char line[MAX_LINE];
    while(fgets(line, sizeof(line), f)){
        char u[64];
        if(sscanf(line, "%63[^,],%*[^\n]", u) == 1){
            if(strcmp(u, username) == 0){ 
				fclose(f); 
				return 1; 
			}
        }
    }
    fclose(f); 
	return 0;
}
static int save_transactions_for_user(const char *username){
    char path[MAX_LINE]; txns_path(username, path, sizeof(path));
    FILE *f = fopen(path, "w");
    if(!f) return 0;
    for(int i = 0; i < txn_count; ++i){
        Transaction *t = &txns[i];
        char safe_note[192]; 
		strncpy(safe_note, t->note, sizeof(safe_note)-1); 
		safe_note[sizeof(safe_note)-1]='\0';
        for(int j=0; safe_note[j]; ++j){
        	if (safe_note[j] == ',') safe_note[j] = ';';
		} 
        fprintf(f, "%d,%s,%s,%.2f,%02d/%02d/%04d,%s\n", t->id, t->type, t->category, t->amount, t->day, t->month, t->year, safe_note);
    }
    fclose(f); return 1;
}
static void load_transactions_for_user(const char *username){
    txn_count = 0;
    char path[MAX_LINE]; 
	txns_path(username, path, sizeof(path));
    FILE *f = fopen(path, "r");
    if(!f) return;
    char line_buffer[MAX_LINE];
    while(fgets(line_buffer, sizeof(line_buffer), f) && txn_count < MAX_TXNS){
        Transaction t; 
		memset(&t, 0, sizeof(t));
        char temp_line[MAX_LINE];
        strncpy(temp_line, line_buffer, sizeof(temp_line) - 1);
        temp_line[sizeof(temp_line) - 1] = '\0';
        temp_line[strcspn(temp_line, "\r\n")] = '\0';
        char *token; int field_index = 0; char date_str[16] = "";
        token = strtok(temp_line, ",");
        while(token != NULL){
            switch(field_index){
                case 0: t.id = atoi(token); break;
                case 1: strncpy(t.type, token, sizeof(t.type) - 1); break;
                case 2: strncpy(t.category, token, sizeof(t.category) - 1); break;
                case 3: t.amount = atof(token); break;
                case 4: strncpy(date_str, token, sizeof(date_str) - 1); break;
                case 5: 
                    strncpy(t.note, token, sizeof(t.note) - 1);
                    for(size_t i = 0; i < strlen(t.note); ++i){
                        if (t.note[i] == ';') t.note[i] = ',';
                    } 
					break;
            }
            token = strtok(NULL, ",");
            field_index++;
        }
        if(field_index >= 5 && t.id > 0){
            if(sscanf(date_str, "%d/%d/%d", &t.day, &t.month, &t.year) == 3){
                 txns[txn_count++] = t;
            } 
			else{
                 fprintf(stderr, "DEBUG: Failed to parse date string '%s' for txn ID %d\n", date_str, t.id);
            }
        }
    }
    fclose(f);
}
static void load_settings_for_user(const char *username){
    monthly_budget = 0.0;
    char path[MAX_LINE]; settings_path(username, path, sizeof(path));
    FILE *f = fopen(path, "r");
    if(!f) return;
    char line[MAX_LINE];
    while(fgets(line, sizeof(line), f)){
        if(sscanf(line, "budget:%lf", &monthly_budget) == 1) break;
    }
    fclose(f);
}
static void save_settings_for_user(const char *username){
    char path[MAX_LINE]; settings_path(username, path, sizeof(path));
    FILE *f = fopen(path, "w");
    if(!f) return;
    fprintf(f, "budget:%.2f\n", monthly_budget);
    fclose(f);
}

static double sum_income_month(int m, int y){
    double s = 0.0;
    for(int i = 0; i < txn_count; ++i){
        if(strcmp(txns[i].type, "Income") == 0 && txns[i].month == m && txns[i].year == y)
            s += txns[i].amount;
	}
    return s;
}
static double sum_expense_month(int m, int y){
    double s = 0.0;
    for(int i = 0; i < txn_count; ++i){
        if(strcmp(txns[i].type, "Expense") == 0 && txns[i].month == m && txns[i].year == y)
            s += txns[i].amount;
	}
    return s;
}
static int salary_exists_in_month(int m, int y){
    for(int i = 0; i < txn_count; ++i){
        if(strcmp(txns[i].type, "Income") == 0 && strcmp(txns[i].category, "Salary") == 0 && txns[i].month == m && txns[i].year == y)
            return 1;
	}
    return 0;
}
static Transaction* find_txn_by_id(int id){
    for (int i = 0; i < txn_count; ++i){
		if (txns[i].id == id) return &txns[i];
	} 
    return NULL;
}
static int delete_txn_by_id(int id){
    int idx = -1;
    for(int i = 0; i < txn_count; ++i){
		if (txns[i].id == id){ 
			idx = i; 
			break; 
		}
	} 
    if(idx == -1) return 0;
    for(int j = idx; j < txn_count - 1; ++j) txns[j] = txns[j + 1];
    txn_count--;
    return 1;
}
static void get_transaction_details(Transaction *t){
    char tmp[64];
    get_input("Enter amount", tmp, sizeof(tmp)); 
    t->amount = atof(tmp);
    if(t->amount <= 0){ 
		print_error("Invalid amount. Must be greater than 0."); 
		return; 
	}
    get_input("Enter note (optional)", t->note, sizeof(t->note));
}

void add_transaction_flow_with_month(int m_pref, int y_pref){
    if(txn_count >= MAX_TXNS){ 
		print_error("Transaction limit reached."); 
		wait_enter(); 
		return; 
	}
    while(1){
        print_header("ADD TRANSACTION");
        print_menu_item("1) Add Income", C_RESET);
        print_menu_item("2) Add Expense", C_RESET);
        print_menu_item("0) Back", C_RESET);
        print_empty_line();
        char ch[16]; 
		get_input("Enter choice", ch, sizeof(ch));
        if(ch[0] == '0'){ 
			print_footer(); 
			return; 
		}
        Transaction t; 
		memset(&t,0,sizeof(t)); 
		t.id = next_txn_id();
        int is_income = (ch[0] == '1');
        strncpy(t.type, is_income ? "Income" : "Expense", sizeof(t.type)-1);
        t.type[sizeof(t.type)-1] = '\0';
        char datebuf[16], tmp[64];
        if(m_pref && y_pref){
            get_input("Enter day of month (1-31) or empty for 1", tmp, sizeof(tmp));
            int dd = tmp[0] ? atoi(tmp) : 1;
            if(dd < 1 || dd > 31) dd = 1;
            snprintf(datebuf, sizeof(datebuf), "%02d/%02d/%04d", dd, m_pref, y_pref);
        } 
		else{
            get_input("Enter date (DD/MM/YYYY) or empty for today", tmp, sizeof(tmp));
            if(tmp[0] == 0){ 
                time_t time_now = time(NULL); 
				struct tm *tm = localtime(&time_now);
                snprintf(datebuf, sizeof(datebuf), "%02d/%02d/%04d", tm->tm_mday, tm->tm_mon + 1, tm->tm_year + 1900);
            } 
			else if(!is_valid_date(tmp)){ 
                print_error("Invalid date."); 
				wait_enter(); 
				continue; 
            } 
			else{ 
				strncpy(datebuf, tmp, sizeof(datebuf)-1); 
				datebuf[sizeof(datebuf)-1] = '\0'; 
			}
        }
        if(sscanf(datebuf,"%d/%d/%d",&t.day,&t.month,&t.year) != 3){ 
			print_error("Date processing error."); wait_enter(); 
			continue; 
		}
        printf("%s%sChoose %s category:%s\n", INDENT, C_RESET, is_income ? "income" : "expense", C_RESET);
        int sel_idxs[MAX_CATS], sel_count=0;
        for(int i=0; i<cat_count; i++){
            int is_inc_cat = (strcasecmp(cats[i], "Salary")==0 || strcasecmp(cats[i], "Business")==0 || strcasecmp(cats[i], "Other Income")==0);
            if(is_income == is_inc_cat){
                char b[80]; 
				snprintf(b,sizeof(b), "%d) %s", sel_count+1, cats[i]); 
				print_menu_item(b, C_RESET);
                sel_idxs[sel_count++] = i;
            }
        }
        print_menu_item("0) Custom", C_RESET);
        get_input("Enter choice number", tmp, sizeof(tmp));
        int sel_idx = atoi(tmp);
        if(sel_idx == 0){
            get_input(is_income ? "Enter custom income category" : "Enter custom expense category", t.category, sizeof(t.category));
            if(t.category[0]){ 
				add_category_session(t.category); 
				save_categories_for_user(cur_user); 
			}
        } 
		else if(sel_idx > 0 && sel_idx <= sel_count){
            strncpy(t.category, cats[sel_idxs[sel_idx-1]], sizeof(t.category)-1);
            t.category[sizeof(t.category)-1] = '\0';
        } 
		else{ 
			print_error("Invalid selection."); 
			wait_enter(); 
			continue; 
		}
        get_transaction_details(&t);
        if(t.amount <= 0) continue;
        if(is_income && strcasecmp(t.category, "Salary") == 0 && salary_exists_in_month(t.month, t.year)){
            print_error("Salary already added for this month. Cannot add another."); 
			wait_enter(); 
			continue;
        }
        if(!is_income){
            double inc = sum_income_month(t.month, t.year);
            if(inc <= 0.0){ 
				print_error("Cannot add expense: no income recorded for this month."); 
				wait_enter(); 
				continue; 
			}	
            double ex_before = sum_expense_month(t.month, t.year);
            if(ex_before + t.amount > inc){
                printf("%s%sWarning: Expense exceeds income for the month.%s\n", INDENT, C_YELLOW, C_RESET);
                get_input("Proceed? (Y/N)", tmp, sizeof(tmp));
                if(!(tmp[0]=='Y' || tmp[0]=='y')){ 
					print_error("Cancelled."); 
					wait_enter(); 
					continue; 
				}
            }
            if(monthly_budget > 0.0 && ex_before + t.amount > monthly_budget){
                printf("%s%sAlert: Expense crosses monthly budget!%s\n", INDENT, C_B_RED, C_RESET);
            }
        }
        txns[txn_count++] = t;
        save_transactions_for_user(cur_user);
        print_success(is_income ? "Income added successfully." : "Expense added successfully.");
        wait_enter();
        break; 
    }
    print_footer();
}
static void auth_menu(void){
    while(1){
        print_header("AUTHENTICATION");
        print_menu_item("1) Login", C_RESET);
        print_menu_item("2) Register", C_RESET);
        print_menu_item("3) Exit", C_RESET);
        print_empty_line();
        char buf[32], u[64], p[128]; 
        get_input("Enter choice (1-3)", buf, sizeof(buf));
        if(buf[0] == '1'){
            print_header("LOGIN");
            get_input("Enter username", u, sizeof(u));
            get_input("Enter password", p, sizeof(p));
            welcome_animation(NULL);
            if(verify_user_file(u, p)){
                strncpy(cur_user, u, sizeof(cur_user)-1); 
				cur_user[sizeof(cur_user)-1] = '\0';
                load_categories_for_user(cur_user); 
                load_transactions_for_user(cur_user);
                load_settings_for_user(cur_user);
                welcome_animation(cur_user);
                return;
            } 
			else{ 
				print_error("Login failed. Invalid credentials."); 
				wait_enter(); 
			}
        } 
		else if(buf[0] == '2'){
            print_header("REGISTER");
            get_input("Choose a username", u, sizeof(u));
            if (user_exists(u)){ 
				print_error("Username already exists."); 
				wait_enter(); 
				continue; 
			}
            get_input("Choose a password", p, sizeof(p));
            if(u[0] && p[0]){
                char enc[128]; 
				strncpy(enc, p, sizeof(enc)-1); 
				enc[sizeof(enc)-1] = '\0'; 
				xor_str(enc);
                FILE *f = fopen(USERS_CSV, "a");
                if(f){
                    fprintf(f, "%s,%s\n", u, enc); 
					fclose(f);
                    char path[MAX_LINE];
                    txns_path(u, path, sizeof(path)); FILE *g = fopen(path, "w"); 
					if(g) fclose(g);
                    settings_path(u, path, sizeof(path)); g = fopen(path, "w"); 
					if(g){ 
						fprintf(g, "budget:0.00\n"); 
						fclose(g); 
					}
                    load_default_categories(); 
                    strncpy(cur_user, u, sizeof(cur_user)-1); 
					cur_user[sizeof(cur_user)-1] = '\0';
                    save_categories_for_user(cur_user); 
                    cur_user[0] = 0; 
                    load_default_categories(); 
                    print_success("Registered successfully. Please login.");
                } 
				else { print_error("Registration failed (file error)."); }
            } 
			else { print_error("Username and password cannot be empty."); }
            wait_enter();
        } 
		else if(buf[0] == '3' || buf[0] == '0'){ 
			print_header("Goodbye."); 
			exit(0); 
		} 
        else{ 
			print_error("Invalid choice."); 
			wait_enter(); 
		}
        print_footer();
    }
}
int main(void){
    load_default_categories();
    auth_menu();
    while(cur_user[0]){
        print_header("MAIN MENU");
        char greet[80]; snprintf(greet,sizeof(greet),"\t\t\tHello, %s", cur_user); 
        printf("%s%s%s%s\n", INDENT, C_CYAN, greet, C_RESET);
        print_empty_line();
        print_menu_item("1) Add Transaction (Quick)", C_RESET);
        print_menu_item("2) Manage Transactions (Edit/Delete/Search)", C_RESET);
        print_menu_item("3) Manage Categories (View/Add)", C_RESET);
        print_menu_item("4) View Detailed Summary (Recent Transcation/Monthly/Yearly)", C_RESET);
        print_menu_item("5) Set Monthly Budget", C_RESET);
        print_menu_item("6) Export Report (TXT)", C_RESET);
        print_menu_item("7) Settings (Password/About)", C_RESET);
        print_menu_item("8) Save & Logout", C_RESET);
        print_menu_item("0) Exit", C_RESET);
        print_empty_line();
        char buf[32]; get_input("Enter choice", buf, sizeof(buf));
        if(buf[0]=='0'){ 
            save_transactions_for_user(cur_user); 
            save_settings_for_user(cur_user); 
            save_categories_for_user(cur_user); 
            print_header("Goodbye."); 
            break; 
        } 
		else if(strcmp(buf,"1")==0) add_transaction_flow_with_month(0,0);
        else if (strcmp(buf,"2")==0) manage_transactions_menu();
        else if (strcmp(buf,"3")==0) manage_categories_menu();
        else if (strcmp(buf,"4")==0) view_summary_menu();
        else if (strcmp(buf,"5")==0) set_budget_menu();
        else if (strcmp(buf,"6")==0) generate_export_report();
        else if (strcmp(buf,"7")==0) settings_menu();
        else if (strcmp(buf,"8")==0){ 
            save_transactions_for_user(cur_user); 
            save_settings_for_user(cur_user); 
            save_categories_for_user(cur_user);
            cur_user[0]=0; 
            auth_menu(); 
        } 
		else{ 
			print_error("Invalid choice."); 
			wait_enter(); 
		}
        print_footer();
    }
    return 0;
}
void manage_transactions_menu(void){
    while(1){
        print_header("MANAGE TRANSACTIONS");
        print_menu_item("1) Add Transaction (Quick)", C_RESET);
        print_menu_item("2) Edit Transaction by ID", C_RESET);
        print_menu_item("3) Delete Transaction by ID", C_RESET);
        print_menu_item("4) Search Transactions by Date (DD/MM/YYYY)", C_RESET);
        print_menu_item("0) Back", C_RESET);
        char buf[32]; 
		get_input("Choice", buf, sizeof(buf));
        if(buf[0] == '0'){ 
			print_footer(); 
			return; 
		}
        if(buf[0] == '1'){ add_transaction_flow_with_month(0,0); }
        else if(buf[0] == '2'){
            get_input("Enter transaction ID to edit", buf, sizeof(buf)); 
			int id = atoi(buf);
            Transaction *t = find_txn_by_id(id);
            if(!t){ 
				print_error("Not found."); 
				wait_enter(); 
				continue; 
			}
            print_header("EDIT TRANSACTION");
            char tmp[128];
            snprintf(tmp,sizeof(tmp),"Current Type: %s", t->type); 
			printf("%s%s%s%s\n", INDENT, C_RESET, tmp, C_RESET);
            get_input("Enter new type (Income/Expense) or blank", tmp, sizeof(tmp)); 
			if(tmp[0]){ 
				strncpy(t->type,tmp,sizeof(t->type)-1); 
				t->type[sizeof(t->type)-1]='\0'; 
			}
            snprintf(tmp,sizeof(tmp),"Current Category: %s", t->category); 
			printf("%s%s%s%s\n", INDENT, C_RESET, tmp, C_RESET);
            get_input("Enter new category or blank", tmp, sizeof(tmp)); 
			if(tmp[0]){ 
				strncpy(t->category,tmp,sizeof(t->category)-1); 
				t->category[sizeof(t->category)-1]='\0'; 
			}
            snprintf(tmp,sizeof(tmp),"Current amount: %.2f", t->amount); 
			printf("%s%s%s%s\n", INDENT, C_RESET, tmp, C_RESET);
            get_input("Enter new amount or blank", tmp, sizeof(tmp)); 
			if(tmp[0]) t->amount = atof(tmp);
            char datebuf[16]; 
			snprintf(datebuf,sizeof(datebuf), "%02d/%02d/%04d", t->day, t->month, t->year);
            snprintf(tmp,sizeof(tmp),"Current date: %s", datebuf); 
			printf("%s%s%s%s\n", INDENT, C_RESET, tmp, C_RESET);
            get_input("Enter new date DD/MM/YYYY or blank", tmp, sizeof(tmp));
            if(tmp[0]){ 
                if(is_valid_date(tmp)){ 
                    int dd,mm,yy; 
                    if(sscanf(tmp,"%d/%d/%d",&dd,&mm,&yy) == 3){ 
						t->day=dd; 
						t->month=mm; 
						t->year=yy; 
					}
                } 
				else print_error("Invalid date ignored."); 
            }
            snprintf(tmp,sizeof(tmp),"Current note: %s", t->note[0]?t->note:"NA"); 
			printf("%s%s%s%s\n", INDENT, C_RESET, tmp, C_RESET);
            get_input("Enter new note or blank", tmp, sizeof(tmp)); 
			if(tmp[0]){ 
				strncpy(t->note,tmp,sizeof(t->note)-1); 
				t->note[sizeof(t->note)-1]='\0'; 
			}
            save_transactions_for_user(cur_user); 
			print_success("Updated."); 
			wait_enter();
        } 
		else if(buf[0] == '3'){
            get_input("Enter transaction ID to delete", buf, sizeof(buf)); 
			int id = atoi(buf);
            if(delete_txn_by_id(id)){ 
				save_transactions_for_user(cur_user); 
				print_success("Deleted."); 
			}
            else print_error("Not found.");
            wait_enter();
        } 
		else if(buf[0] == '4'){
            get_input("Enter date DD/MM/YYYY to search", buf, sizeof(buf));
            if(!is_valid_date(buf)){ 
				print_error("Invalid date format."); 
				wait_enter(); 
				continue; 
			}
            char h_buf[128]; 
			snprintf(h_buf, sizeof(h_buf), "Search results for %s", buf);
            print_header(h_buf); 
			int found = 0; 
			int dd,mm,yy; 
			sscanf(buf,"%d/%d/%d",&dd,&mm,&yy);
            for(int i=0;i<txn_count;i++){
                if(txns[i].day==dd && txns[i].month==mm && txns[i].year==yy){
                    char line[256]; 
					char* color = (strcmp(txns[i].type, "Income") == 0) ? C_GREEN : C_RED;
                    snprintf(line,sizeof(line),"ID:%d | %02d/%02d/%04d | %-8s | %-15s | %.2f | %s",
                    						txns[i].id, txns[i].day, txns[i].month, txns[i].year, txns[i].type, txns[i].category, txns[i].amount, txns[i].note[0]?txns[i].note:"NA");
                    printf("%s%s%s%s\n", INDENT, color, line, C_RESET); found++;
                }
            }
            if(!found) printf("%sNo transactions found for that date.\n", INDENT);
            wait_enter();
        } 
		else{ 
			print_error("Invalid choice."); 
			wait_enter(); 
		}
        print_footer();
    }
}
void manage_categories_menu(void){
    while(1){
        print_header("MANAGE CATEGORIES");
        print_menu_item("1) View categories", C_RESET);
        print_menu_item("2) Add category (session)", C_RESET);
        print_menu_item("0) Back", C_RESET);
        char c[64]; 
		get_input("Choice", c, sizeof(c));
        if(c[0] == '0'){ 
			print_footer(); 
			return; 
		}
        if(c[0] == '1'){
            print_header("CATEGORIES");
            for(int i=0;i<cat_count;i++){ 
				char line[128]; 
				snprintf(line,sizeof(line), "%d) %s", i+1, cats[i]); 
				print_menu_item(line, C_RESET); 
			}
            wait_enter();
        } 
		else if(c[0] == '2'){
            char name[64]; 
			get_input("Enter new category name", name, sizeof(name));
            add_category_session(name);
            save_categories_for_user(cur_user);
            print_success("Added and saved."); 
            wait_enter();
        } 
		else{ 
			print_error("Invalid choice."); 
			wait_enter(); 
		}
        print_footer();
    }
}
void view_summary_menu(void){
    while(1){
        print_header("SUMMARY");
        print_menu_item("1) Recent Transaction", C_RESET);
        print_menu_item("2) Monthly summary", C_RESET);
        print_menu_item("3) Yearly summary", C_RESET);
        print_menu_item("0) Back", C_RESET);
        char c[64]; 
		get_input("Choice", c, sizeof(c));
        if(c[0] == '0'){ 
			print_footer(); 
			return; 
		}
        if(c[0] == '1'){
            print_header("RECENT TRANSACTIONS");
            if(txn_count == 0){ 
				printf("%sNo transactions recorded.\n", INDENT);
            } 
			else{
                int count = (txn_count < 10) ? txn_count : 10;
                for(int i = txn_count - count; i < txn_count; ++i){
                    Transaction *t = &txns[i];
                    char line[256]; 
					char *color = (strcmp(t->type, "Income") == 0) ? C_GREEN : C_RED;
                    snprintf(line, sizeof(line), "ID:%d | %02d/%02d/%04d | %-8s | %-15s | %.2f | %s",
                             t->id, t->day, t->month, t->year, t->type, t->category, t->amount, t->note[0] ? t->note : "NA");
                    printf("%s%s%s%s\n", INDENT, color, line, C_RESET);
                }
                char count_msg[64]; 
				snprintf(count_msg, sizeof(count_msg), "Showing %d most recent transactions", count);
                print_empty_line(); 
				printf("%s%s%s%s\n", INDENT, C_RESET, count_msg, C_RESET);
            }
            wait_enter();
        } 
		else if(c[0] == '2'){
            get_input("Enter month (1-12)", c, sizeof(c)); 
			int m = atoi(c);
            get_input("Enter year (e.g., 2025)", c, sizeof(c)); 
			int y = atoi(c);
            double inc = sum_income_month(m,y), ex = sum_expense_month(m,y); 
			double net = inc - ex;
            char h_buf[128]; 
			snprintf(h_buf, sizeof(h_buf), "Monthly Summary %02d/%04d", m, y);
            print_header(h_buf);
            char l1[80], l2[80], l3[80];
            snprintf(l1,sizeof(l1),"Total Income : Rs. %.2f", inc); 
			printf("%s%s%s%s\n", INDENT, C_B_GREEN, l1, C_RESET);
            snprintf(l2,sizeof(l2),"Total Expense: Rs. %.2f", ex); 
			printf("%s%s%s%s\n", INDENT, C_B_RED, l2, C_RESET);
            snprintf(l3,sizeof(l3),"Net Savings  : Rs. %.2f", net); 
			printf("%s%s%s%s\n", INDENT, C_YELLOW, l3, C_RESET);
            printf("\n%s--- Financial Health ---\n", INDENT);
            if (ex > inc) { print_error("Health: Expenses exceed income!");
            } 
			else{
                double ratio = inc ? (ex/inc*100.0) : 0;
                if(ratio > 80.0){ 
					printf("%s%sHealth: High spending (>80%% of income)%s\n", INDENT, C_YELLOW, C_RESET);
                } 
				else{ print_success("Health: Good"); }
            }
            wait_enter();
        } 
		else if(c[0] == '3'){
            get_input("Enter year (e.g., 2025)", c, sizeof(c)); 
			int y = atoi(c);
            double yi=0, ye=0; 
			int months_present=0;
            for(int m=1;m<=12;m++){
                double inc = sum_income_month(m,y), ex = sum_expense_month(m,y);
                if(inc || ex) months_present++;
                yi+=inc; 
				ye+=ex;
            }
            char h_buf[128]; 
			snprintf(h_buf, sizeof(h_buf), "Yearly Summary %04d", y); 
			print_header(h_buf);
            char l1[80], l2[80], l3[80];
            snprintf(l1,sizeof(l1),"Year Income : Rs. %.2f", yi); 
			printf("%s%s%s%s\n", INDENT, C_B_GREEN, l1, C_RESET);
            snprintf(l2,sizeof(l2),"Year Expense: Rs. %.2f", ye); 
			printf("%s%s%s%s\n", INDENT, C_B_RED, l2, C_RESET);
            snprintf(l3,sizeof(l3),"Year Savings: Rs. %.2f", yi-ye); 
			printf("%s%s%s%s\n", INDENT, C_YELLOW, l3, C_RESET);
            if(months_present < 12){
                char tmp[128]; 
				snprintf(tmp,sizeof(tmp),"Note: data present for %d month(s).", months_present);
                printf("%s%s%s%s\n", INDENT, C_RESET, tmp, C_RESET);
            }
            wait_enter();
        } 
		else{ 
			print_error("Invalid choice."); 
			wait_enter(); 
		}
        print_footer();
    }
}
void set_budget_menu(void){
    print_header("SET BUDGET");
    char b[64]; get_input("Enter monthly budget amount (0 to disable)", b, sizeof(b));
    monthly_budget = atof(b);
    save_settings_for_user(cur_user);
    print_success("Budget saved.");
    wait_enter();
    print_footer();
}
void generate_export_report(void){
    print_header("GENERATE & EXPORT REPORT");
    char buf[32]; 
    get_input("Enter month (1-12)", buf, sizeof(buf)); int m = atoi(buf);
    get_input("Enter year (YYYY)", buf, sizeof(buf)); int y = atoi(buf);
    if(m < 1 || m > 12 || y < 1900 || y > 9999){
        print_error("Invalid month or year. Aborting."); 
		wait_enter(); 
		print_footer(); 
		return;
    }
    char fname[128]; 
	snprintf(fname,sizeof(fname),"report_%s_%02d-%04d.txt", cur_user, m, y);
    FILE *f = fopen(fname, "w");
    if(!f){ 
		print_error("Failed to create report file."); 
		wait_enter(); 
		print_footer(); 
		return; 
	}
    fprintf(f, "================================================================================\n");
    fprintf(f, "                      FINANCIAL REPORT: %02d/%04d\n", m, y);
    fprintf(f, "                             User: %s\n", cur_user);
    fprintf(f, "================================================================================\n");
    fprintf(f, "  ID | DATE       | TYPE     | CATEGORY           | AMOUNT (Rs) | NOTE\n");
    fprintf(f, "--------------------------------------------------------------------------------\n");
    int found_count = 0; 
	double total_income = 0.0; 
	double total_expense = 0.0;
    for(int i=0;i<txn_count;i++){
		if(txns[i].month==m && txns[i].year==y){
        	found_count++;
        	if(strcmp(txns[i].type, "Income") == 0) total_income += txns[i].amount;
        	else total_expense += txns[i].amount;
        	char safe_note[192]; snprintf(safe_note, sizeof(safe_note), "%.30s", txns[i].note);
        	fprintf(f, "%4d | %02d/%02d/%04d | %-8s | %-18s | %11.2f | %s\n", 
                txns[i].id, txns[i].day, txns[i].month, txns[i].year, 
                txns[i].type, txns[i].category, txns[i].amount, safe_note);
	    }
    }
    fprintf(f, "--------------------------------------------------------------------------------\n");
    if(found_count == 0){
        fprintf(f, "                             No transactions recorded for this period.\n");
    } 
	else{
        fprintf(f, "TOTAL INCOME:                                                 %11.2f\n", total_income);
        fprintf(f, "TOTAL EXPENSE:                                                %11.2f\n", total_expense);
        fprintf(f, "NET BALANCE:                                                  %11.2f\n", total_income - total_expense);
    }
    fprintf(f, "================================================================================\n");
    fclose(f);
    char mmsg[128]; snprintf(mmsg,sizeof(mmsg),"Saved to: %s", fname);
    print_success("Report exported successfully (TXT format).");
    printf("%s%s%s%s\n", INDENT, C_RESET, mmsg, C_RESET);
    wait_enter();
    print_footer();
}
void settings_menu(void){
    while(1){
        print_header("SETTINGS");
        print_menu_item("1) Change password", C_RESET);
        print_menu_item("2) About", C_RESET);
        print_menu_item("0) Back", C_RESET);
        char c[64]; get_input("Choice", c, sizeof(c));
        if(c[0]=='0'){ 
			print_footer(); 
			return; 
		}
        if(c[0]=='1'){
            char curp[128], np[128]; 
            get_input("Enter current password", curp, sizeof(curp));
            if(!verify_user_file(cur_user, curp)){ 
				print_error("Incorrect current password."); 
				wait_enter(); 
				continue; 
			}
            get_input("Enter new password", np, sizeof(np));
            FILE *f = fopen(USERS_CSV, "r"); 
			if(!f) return;
            FILE *t = fopen("users_tmp.csv", "w"); 
			if(!t){ 
				fclose(f); 
				return; 
			}
            char line[MAX_LINE];
            while(fgets(line, sizeof(line), f)){
                char u[64], penc[128];
                if(sscanf(line, "%63[^,],%127[^\n]", u, penc) == 2){
                    if(strcmp(u, cur_user) == 0){
                        char enc[128]; 
						strncpy(enc, np, sizeof(enc)-1); 
						enc[sizeof(enc)-1]='\0'; 
						xor_str(enc);
                        fprintf(t, "%s,%s\n", u, enc);
                    } 
					else fprintf(t, "%s", line);
                }
            }
            fclose(f); 
			fclose(t);
            remove(USERS_CSV); 
			rename("users_tmp.csv", USERS_CSV);
            print_success("Password changed."); 
			wait_enter();
        } 
		else if(c[0]=='2'){
            print_header("ABOUT");
            printf("%sPersonal Budget Tracker\n", INDENT);
            printf("%sDevelopers: Mahandar Kumar & Tushar Kumar\n", INDENT);
            printf("%sFAST-NUCES Karachi\n", INDENT);
            printf("%sThis console application was built as a semester project.\n", INDENT);
            wait_enter();
        } 
		else{ 
			print_error("Invalid choice."); 
			wait_enter(); 
		}
        print_footer();
    }
}
