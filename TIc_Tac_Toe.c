#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h> // toupper() ব্যবহারের জন্য
#include <sqlite3.h> // SQLite ডাটাবেসের জন্য

// গ্লোবাল ভেরিয়েবল
sqlite3 *db; // ডাটাবেস কানেকশন হ্যান্ডেল
char board[3][3];
int winner_found = 0;
int draw = 0;

// ডাটাবেস ফাংশনের প্রোটোটাইপ
void setup_database();
int get_or_create_player_id(const char* username);
void update_player_stats(int player_id, char result_type);
void display_scoreboard();
static int scoreboard_callback(void *NotUsed, int argc, char **argv, char **azColName);

// গেম লজিক ফাংশনের প্রোটোটাইপ
void initialize_board();
void display_board();
int check_win();
int check_draw();
void play_game(char* p1_name, char* p2_name, int p1_id, int p2_id);

// --- ডাটাবেস সংক্রান্ত ফাংশন (Database Functions) ---

// ডাটাবেস থেকে ডেটা প্রিন্ট করার জন্য কলব্যাক ফাংশন
static int scoreboard_callback(void *NotUsed, int argc, char **argv, char **azColName) {
    printf("| %-20s | %-5s | %-5s | %-5s |\n",
           argv[1] ? argv[1] : "NULL", // Username
           argv[2] ? argv[2] : "0",    // Wins
           argv[3] ? argv[3] : "0",    // Losses
           argv[4] ? argv[4] : "0");   // Draws
    return 0;
}

// ডাটাবেস সংযোগ ও টেবিল তৈরি করা
void setup_database() {
    int rc;
    char *err_msg = 0;
    const char *sql_create_players =
        "CREATE TABLE IF NOT EXISTS Players("
        "PlayerID INTEGER PRIMARY KEY AUTOINCREMENT, "
        "Username TEXT NOT NULL UNIQUE, "
        "TotalWins INTEGER DEFAULT 0, "
        "TotalLosses INTEGER DEFAULT 0, "
        "TotalDraws INTEGER DEFAULT 0);";

    // tictactoe_records.db নামে ডাটাবেস ওপেন বা তৈরি করা
    rc = sqlite3_open("tictactoe_records.db", &db);
    if (rc != SQLITE_OK) {
        fprintf(stderr, "❌ Error: Cannot open database: %s\n", sqlite3_errmsg(db));
        // যদি ডাটাবেস ওপেন না হয়, প্রোগ্রাম বন্ধ করে দিন
        exit(1);
    }

    // Players টেবিল তৈরি করা
    rc = sqlite3_exec(db, sql_create_players, 0, 0, &err_msg);
    if (rc != SQLITE_OK) {
        fprintf(stderr, "❌ SQL Error (Create Players): %s\n", err_msg);
        sqlite3_free(err_msg);
    } else {
        printf("✅ Database Setup Complete. (File: tictactoe_records.db)\n\n");
    }
}

// প্লেয়ার ID খুঁজে বের করা বা নতুন প্লেয়ার তৈরি করা
int get_or_create_player_id(const char* username) {
    sqlite3_stmt *stmt;
    int rc;
    int player_id = -1;
    const char *sql_select = "SELECT PlayerID FROM Players WHERE Username = ?;";
    const char *sql_insert = "INSERT INTO Players (Username) VALUES (?);";

    // 1. প্লেয়ারকে খুঁজে বের করার চেষ্টা
    rc = sqlite3_prepare_v2(db, sql_select, -1, &stmt, 0);
    if (rc == SQLITE_OK) {
        sqlite3_bind_text(stmt, 1, username, -1, SQLITE_STATIC);
        if (sqlite3_step(stmt) == SQLITE_ROW) {
            player_id = sqlite3_column_int(stmt, 0);
        }
        sqlite3_finalize(stmt);
    }

    // 2. যদি না পাওয়া যায়, তবে নতুন করে তৈরি করা
    if (player_id == -1) {
        rc = sqlite3_prepare_v2(db, sql_insert, -1, &stmt, 0);
        if (rc == SQLITE_OK) {
            sqlite3_bind_text(stmt, 1, username, -1, SQLITE_STATIC);
            if (sqlite3_step(stmt) == SQLITE_DONE) {
                player_id = sqlite3_last_insert_rowid(db); // নতুন ID নেওয়া
            }
            sqlite3_finalize(stmt);
        }
    }
    return player_id;
}

// জয়, হার বা ড্র এর ভিত্তিতে প্লেয়ারের রেকর্ড আপডেট করা
void update_player_stats(int player_id, char result_type) {
    char *sql_update;

    if (player_id == -1) return;

    if (result_type == 'W') { // জয় (Win)
        sql_update = "UPDATE Players SET TotalWins = TotalWins + 1 WHERE PlayerID = ?;";
    } else if (result_type == 'L') { // হার (Loss)
        sql_update = "UPDATE Players SET TotalLosses = TotalLosses + 1 WHERE PlayerID = ?;";
    } else if (result_type == 'D') { // ড্র (Draw)
        sql_update = "UPDATE Players SET TotalDraws = TotalDraws + 1 WHERE PlayerID = ?;";
    } else {
        return;
    }

    sqlite3_stmt *stmt;
    int rc = sqlite3_prepare_v2(db, sql_update, -1, &stmt, 0);

    if (rc == SQLITE_OK) {
        sqlite3_bind_int(stmt, 1, player_id);

        if (sqlite3_step(stmt) != SQLITE_DONE) {
            fprintf(stderr, "❌ Database Update failed: %s\n", sqlite3_errmsg(db));
        } else {
            //printf("Stats updated for Player ID: %d (%c)\n", player_id, result_type);
        }
        sqlite3_finalize(stmt);
    }
}

// স্কোরবোর্ড প্রদর্শন করা
void display_scoreboard() {
    char *err_msg = 0;
    const char *sql_select = "SELECT PlayerID, Username, TotalWins, TotalLosses, TotalDraws FROM Players ORDER BY TotalWins DESC, TotalDraws DESC;";

    printf("\n\n=============== Global Scoreboard ==============\n");
    printf("| %-20s | %-5s | %-5s | %-5s |\n", "Username", "Wins", "Loss", "Draw");
    printf("--------------------------------------------------\n");

    int rc = sqlite3_exec(db, sql_select, scoreboard_callback, 0, &err_msg);
    if (rc != SQLITE_OK) {
        fprintf(stderr, "❌ Failed to fetch data: %s\n", err_msg);
        sqlite3_free(err_msg);
    }
    printf("==================================================\n");
}


// --- গেম লজিক ফাংশন (Game Logic Functions) ---

void initialize_board() {
    int i, j;
    for (i = 0; i < 3; i++) {
        for (j = 0; j < 3; j++) {
            board[i][j] = ' ';
        }
    }
    winner_found = 0;
    draw = 0;
}

void display_board() {
    system("cls"); // Windows কনসোল পরিষ্কার করার জন্য
    printf("\n\t\t--- Tic Tac Toe ---\n\n");
    printf("\t\t  1   2   3\n");
    printf("\t\t-------------\n");
    for (int i = 0; i < 3; i++) {
        printf("\t\t%d | %c | %c | %c |\n", i+1, board[i][0], board[i][1], board[i][2]);
        if (i < 2) printf("\t\t-------------\n");
    }
    printf("\t\t-------------\n");
}

// জেতার শর্ত পরীক্ষা করা
int check_win() {
    int i;

    // রো এবং কলাম পরীক্ষা
    for (i = 0; i < 3; i++) {
        if (board[i][0] == board[i][1] && board[i][1] == board[i][2] && board[i][0] != ' ') return 1; // রো
        if (board[0][i] == board[1][i] && board[1][i] == board[2][i] && board[0][i] != ' ') return 1; // কলাম
    }

    // কর্ণ পরীক্ষা
    if (board[0][0] == board[1][1] && board[1][1] == board[2][2] && board[0][0] != ' ') return 1;
    if (board[0][2] == board[1][1] && board[1][1] == board[2][0] && board[0][2] != ' ') return 1;

    return 0; // কেউ জেতেনি
}

// ড্র পরীক্ষা করা
int check_draw() {
    int i, j;
    for (i = 0; i < 3; i++) {
        for (j = 0; j < 3; j++) {
            if (board[i][j] == ' ') return 0; // বোর্ড এখনো খালি আছে
        }
    }
    return 1; // ড্র
}

// মূল গেম ফাংশন
void play_game(char* p1_name, char* p2_name, int p1_id, int p2_id) {
    int row, col, move_count = 0;
    char current_marker = 'X';
    int current_player_id = p1_id;
    char* current_player_name = p1_name;

    initialize_board();

    while (!winner_found && !draw) {
        display_board();

        printf("\n\t%s (%c) এর চাল। সারি (1-3) এবং কলাম (1-3) লিখুন: ", current_player_name, current_marker);

        // ইনপুট নেওয়া
        if (scanf("%d %d", &row, &col) != 2) {
             // অবৈধ ইনপুট (যেমন অক্ষর) হ্যান্ডেল করা
            printf("\n\t❌ অবৈধ ইনপুট। শুধু সংখ্যা লিখুন।\n");
            while (getchar() != '\n'); // বাফার পরিষ্কার করা
            continue;
        }

        // 1-ভিত্তিক ইনপুটকে 0-ভিত্তিক ইন্ডেক্সে রূপান্তর
        row--;
        col--;

        // বৈধ চাল পরীক্ষা করা
        if (row >= 0 && row < 3 && col >= 0 && col < 3 && board[row][col] == ' ') {
            board[row][col] = current_marker;
            move_count++;

            // জেতা বা ড্র পরীক্ষা
            if (check_win()) {
                winner_found = 1;
                break;
            } else if (check_draw()) {
                draw = 1;
                break;
            }

            // পরের প্লেয়ারের কাছে চাল দেওয়া
            current_marker = (current_marker == 'X') ? 'O' : 'X';
            current_player_id = (current_player_id == p1_id) ? p2_id : p1_id;
            current_player_name = (current_player_name == p1_name) ? p2_name : p1_name;

        } else {
            printf("\n\t❌ অবৈধ চাল। স্থানটি হয় ভরা বা মানটি পরিসরের বাইরে। আবার চেষ্টা করুন।\n");
        }
    }

    display_board(); // চূড়ান্ত বোর্ড প্রদর্শন

    // ডাটাবেসে ফলাফল সংরক্ষণ
    printf("\n------------------------------------------------\n");
    if (winner_found) {
        printf("\t🎉 অভিনন্দন! %s (%c) জিতেছে!\n", current_player_name, current_marker);

        // জয়ী প্লেয়ারের রেকর্ড আপডেট
        update_player_stats(current_player_id, 'W');

        // পরাজিত প্লেয়ারের রেকর্ড আপডেট
        int loser_id = (current_player_id == p1_id) ? p2_id : p1_id;
        update_player_stats(loser_id, 'L');

    } else if (draw) {
        printf("\t🤝 ম্যাচ ড্র! কেউ জেতেনি।\n");
        // উভয় প্লেয়ারের ড্র রেকর্ড আপডেট
        update_player_stats(p1_id, 'D');
        update_player_stats(p2_id, 'D');
    }
    printf("------------------------------------------------\n");

}

// --- Main Function ---

int main() {
    char p1_name[50], p2_name[50];
    int p1_id, p2_id;
    char play_again = 'Y';

    // 1. ডাটাবেস সেটআপ
    setup_database();

    // 2. খেলোয়াড়দের নাম ইনপুট নেওয়া
    printf("Player X এর নাম লিখুন: ");
    scanf("%s", p1_name);
    printf("Player O এর নাম লিখুন: ");
    scanf("%s", p2_name);

    // 3. ডাটাবেস থেকে ID পাওয়া বা নতুন প্লেয়ার তৈরি করা
    p1_id = get_or_create_player_id(p1_name);
    p2_id = get_or_create_player_id(p2_name);

    if (p1_id == -1 || p2_id == -1) {
        fprintf(stderr, "❌ ডাটাবেস থেকে প্লেয়ার ID পেতে ব্যর্থ। গেম খেলা সম্ভব নয়।\n");
        sqlite3_close(db);
        return 1;
    }


    // 4. গেম শুরু
    while (toupper(play_again) == 'Y') {
        play_game(p1_name, p2_name, p1_id, p2_id);

        // আবার খেলার সুযোগ
        printf("\nআপনি কি আবার খেলতে চান? (Y/N): ");
        scanf(" %c", &play_again);
    }

    // 5. স্কোরবোর্ড প্রদর্শন ও ডাটাবেস বন্ধ
    display_scoreboard();
    sqlite3_close(db);
    printf("\nধন্যবাদ! ডাটাবেস সংযোগ বিচ্ছিন্ন হয়েছে। প্রোগ্রাম শেষ।\n");

    return 0;
}
