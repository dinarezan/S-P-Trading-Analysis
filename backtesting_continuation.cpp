#include <iostream>
#include <fstream>
#include <vector>
#include <string>
#include <iomanip>

using namespace std;
typedef unsigned long long u64;

// --- DIRECTION FILTERS ---
const bool ALLOW_LONG = true;  // Set to false to disable Longs
const bool ALLOW_SHORT = false; // Set to false to disable Shorts

// --- FILE SETTINGS ---
const string LEVEL_FILE = "Levels\\RTH_VAH.csv";
const string WINRATE_OUT = "Results\\VAH_Long_below_WinRate.csv";
const string PROFIT_OUT  = "Results\\VAH_Long_below_Profit.csv";

struct Level {
    u64 timestamp; 
    double price;        
};

struct Tick {
    u64 ts; 
    double price;
};

struct ActiveTrade {
    Level data;
    bool is_entered = false;
    int direction = 0; 
    double tp_price = 0;
    double sl_price = 0;
    u64 entry_day = 0;
    ActiveTrade(Level l) : data(l) {}
};

u64 getDay(u64 ts) {
    return ts / 1000000000ULL; 
}

void runBacktest() {
    // Parameter Lists
    vector<int> sl_values = {10, 13, 16, 19, 22, 25, 28, 31, 34, 37}; 
    vector<int> tp_values = {15, 20, 25, 30, 35, 40, 45, 50, 55, 60};
    //vector<int> tp_values = {55, 60};
    // 1. LOAD LEVELS
    vector<Level> all_levels;
    ifstream l_file(LEVEL_FILE);
    string line;
    while (getline(l_file, line)) {
        if (line.empty()) continue;
        size_t comma = line.find(',');
        u64 ts = stoull(line.substr(0, comma));
        //ts += 60000000ULL; /*This line sets the A session POC level on the end of the day. Uncomment for offsetting any other level*/
        all_levels.push_back({ts, stod(line.substr(comma + 1))});
    }
    l_file.close();

    // 2. LOAD ALL TICKS INTO RAM
    cout << "Loading 200M ticks into RAM (5GB usage)..." << endl;
    vector<Tick> tick_data;
    tick_data.reserve(199923668); 

    ifstream t_file("RTH_Yearly_Tick_Data.csv");
    while (getline(t_file, line)) {
        if (line.empty()) continue;

        size_t firstSemi = line.find(';');
        size_t secondSemi = line.find(';', firstSemi + 1); // Find the second separator       
        if (firstSemi == string::npos || secondSemi == string::npos) continue;
        string ts_str = line.substr(0, firstSemi);
        //if (ts_str.length() > 14) ts_str = ts_str.substr(0, 14); 
        // 2. Extract price (between the two semicolons)
        string price_str = line.substr(firstSemi + 1, secondSemi - firstSemi - 1);
        try {
            // Now accurately pushing back the data
            tick_data.push_back({ stoull(ts_str), stod(price_str) });
        } catch (...) { continue; }
    }
    t_file.close();
    cout << "RAM Load Complete. Starting Search..." << endl;

    // Data Structures for Matrices
    vector<vector<double>> profitability_matrix(tp_values.size(), vector<double>(sl_values.size()));
    vector<vector<long long>> net_profit_matrix(tp_values.size(), vector<long long>(sl_values.size()));

    // 3. GRID SEARCH
    for (size_t t = 0; t < tp_values.size(); ++t) {
        for (size_t s = 0; s < sl_values.size(); ++s) {
            int current_tp = tp_values[t];
            int current_sl = sl_values[s];
            int tp_sum = 0, sl_sum = 0;
            size_t level_idx = 0;
            vector<ActiveTrade> watchlist; 

            for (const auto& tick : tick_data) {
                while (level_idx < all_levels.size() && (tick.ts >= all_levels[level_idx].timestamp)) {
                    watchlist.push_back(ActiveTrade(all_levels[level_idx]));
                    level_idx++;
                }

                for (size_t i = 0; i < watchlist.size(); ) {
                    ActiveTrade& trade = watchlist[i];
                    if (!trade.is_entered) {
                        if (trade.direction == 0) {
                            if (ALLOW_SHORT && tick.price > trade.data.price) trade.direction = 1;      
                            else if (ALLOW_LONG && tick.price < trade.data.price) trade.direction = -1; 
                            i++;
                        } 
                        // If price came from ABOVE (1), we enter SHORT
                        else if (trade.direction == 1 && ALLOW_SHORT && tick.price <= trade.data.price) {
                            trade.is_entered = true;
                            trade.entry_day = getDay(tick.ts);
                            trade.tp_price = trade.data.price - (current_tp * 0.25);
                            trade.sl_price = trade.data.price + (current_sl * 0.25);
                            i++;
                        }
                        // If price came from BELOW (-1), we enter LONG
                        else if (trade.direction == -1 && ALLOW_LONG && tick.price >= trade.data.price) {
                            trade.is_entered = true;
                            trade.entry_day = getDay(tick.ts);
                            trade.tp_price = trade.data.price + (current_tp * 0.25);
                            trade.sl_price = trade.data.price - (current_sl * 0.25);
                            i++;
                        }
                        else i++;
                    } else {
                        if (getDay(tick.ts) != trade.entry_day) {
                            watchlist.erase(watchlist.begin() + i);
                        } else {
                            bool closed = false;
                            // Re-using direction to check the flipped targets
                            if (trade.direction == 1) { // We entered SHORT because we came from above
                                if (tick.price <= trade.tp_price) { tp_sum++; closed = true; }
                                else if (tick.price >= trade.sl_price) { sl_sum++; closed = true; }
                            } else { // We entered LONG because we came from below
                                if (tick.price >= trade.tp_price) { tp_sum++; closed = true; }
                                else if (tick.price <= trade.sl_price) { sl_sum++; closed = true; }
                            }

                            if (closed) watchlist.erase(watchlist.begin() + i);
                            else i++;
                        }
                    }
                }
            }
            // Calculations
            double total_trades = tp_sum + sl_sum;
            profitability_matrix[t][s] = (total_trades > 0) ? (double)tp_sum / total_trades : 0.0;
            net_profit_matrix[t][s] = (long long)(tp_sum * current_tp) - (long long)(sl_sum * current_sl);

            cout << "DONE -> TP: " << current_tp << " | SL: " << current_sl 
                 << " | TP sum: " << tp_sum << " | SL sum: " << sl_sum
                 << " | WinRate: " << fixed << setprecision(2) << profitability_matrix[t][s] * 100 << "%"
                 << " | Net: " << net_profit_matrix[t][s] << " ticks" << endl;
        }
    }

    // 4. WRITE CSV FILES
    // File 1: Profitability
    ofstream f_prob(WINRATE_OUT);
    f_prob << "TP/SL,";
    for (int sl : sl_values) f_prob << sl << ",";
    f_prob << "\n";
    for (size_t t = 0; t < tp_values.size(); ++t) {
        f_prob << tp_values[t] << ",";
        for (size_t s = 0; s < sl_values.size(); ++s) {
            f_prob << fixed << setprecision(4) << profitability_matrix[t][s] << ",";
        }
        f_prob << "\n";
    }
    f_prob.close();

    // File 2: Profit
    ofstream f_prof(PROFIT_OUT);
    f_prof << "TP/SL,";
    for (int sl : sl_values) f_prof << sl << ",";
    f_prof << "\n";
    for (size_t t = 0; t < tp_values.size(); ++t) {
        f_prof << tp_values[t] << ",";
        for (size_t s = 0; s < sl_values.size(); ++s) {
            f_prof << net_profit_matrix[t][s] << ",";
        }
        f_prof << "\n";
    }
    f_prof.close();

    cout << "\nCreated WinRate.csv and Profit.csv" << endl;
}

int main() {
    runBacktest();
    return 0;
}