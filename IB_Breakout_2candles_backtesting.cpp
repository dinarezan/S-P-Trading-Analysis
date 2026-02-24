#include <iostream>
#include <fstream>
#include <vector>
#include <string>
#include <sstream>
#include <iomanip>
#include <algorithm>
#include <filesystem>

using namespace std;
namespace fs = std::filesystem;

struct Tick {
    long long timestamp;
    double price;
    int volume;
};

struct Candle {
    long long timestamp;
    double open, high, low, close;
    long long volume;
};

long long add_minutes(long long ts, int minutes_to_add) {
    long long date_part = ts / 1000000000LL;
    long long time_part = ts % 1000000000LL;
    int hh = (int)(time_part / 10000000);
    int mm = (int)((time_part / 100000) % 100);
    int rest = (int)(time_part % 100000);
    mm += minutes_to_add;
    while (mm >= 60) { mm -= 60; hh += 1; }
    return (date_part * 1000000000LL) + (hh * 10000000LL) + (mm * 100000LL) + rest;
}

int get_time_part(long long ts) { return (int)(ts % 1000000000LL); }

void run_backtest() {
    int timeframe;
    cout << "Enter candle timeframe in minutes: ";
    cin >> timeframe;

    ifstream file("RTH_Yearly_Tick_Data.csv");
    if (!file.is_open()) { cerr << "Error: File not found." << endl; return; }

    if (!fs::exists("Results")) fs::create_directory("Results");
    ofstream trade_out("Results/IB_Breakout_Single.csv");
    trade_out << "Timestamp;Direction;EntryPrice;ExitPrice;Result;Ticks\n";

    string line;
    vector<Tick> daily_ticks;
    long long current_date = -1;
    int tp_count = 0, sl_count = 0, neutral_days = 0;
    double total_tp_ticks = 0, total_sl_ticks = 0;

    auto process_day = [&](vector<Tick>& ticks) {
        if (ticks.empty()) return;
        vector<Candle> day_candles;
        long long current_candle_start = (ticks[0].timestamp / 1000000000LL) * 1000000000LL + 93000000;
        long long day_end_ts = (ticks[0].timestamp / 1000000000LL) * 1000000000LL + 160000000;
        size_t tick_idx = 0;

        while (current_candle_start < day_end_ts) {
            long long next_candle_ts = add_minutes(current_candle_start, timeframe);
            Candle c = {current_candle_start, -1, -1, 1e9, -1, 0};
            bool has_data = false;
            while (tick_idx < ticks.size() && ticks[tick_idx].timestamp < next_candle_ts) {
                double p = ticks[tick_idx].price;
                if (!has_data) { c.open = p; has_data = true; }
                c.high = max(c.high, p); c.low = min(c.low, p); c.close = p;
                c.volume += ticks[tick_idx].volume;
                tick_idx++;
            }
            if (has_data) day_candles.push_back(c);
            current_candle_start = next_candle_ts;
        }

        double ib_high = -1.0, ib_low = 1e9;
        for (const auto& t : ticks) {
            int t_time = get_time_part(t.timestamp);
            if (t_time >= 93000000 && t_time < 103000000) {
                ib_high = max(ib_high, t.price); ib_low = min(ib_low, t.price);
            }
        }

        int direction = 0; 
        double entry_p = 0, tp_p = 0, sl_p = 0;
        long long signal_time_limit = 0;

        // Task: Find first candle closing outside IB with internal strength condition
        for (const auto& c : day_candles) {
            if (get_time_part(c.timestamp) < 103000000) continue;
            double mid = (c.high + c.low) / 2.0;
            double upper_quartile = (c.high + mid) / 2.0;
            double lower_quartile = (c.low + mid) / 2.0;

            if (c.close > ib_high && c.close >= upper_quartile) { // Break UP and close in upper half
                direction = 1; entry_p = lower_quartile; tp_p = c.high; sl_p = c.low;
                signal_time_limit = add_minutes(c.timestamp, timeframe);
                break;
            } else if (c.close < ib_low && c.close <= lower_quartile) { // Break DOWN and close in lower half
                direction = -1; entry_p = upper_quartile; tp_p = c.low; sl_p = c.high;
                signal_time_limit = add_minutes(c.timestamp, timeframe);
                break;
            }
        }

        if (direction != 0) {
            bool entered = false, finished = false;
            long long entry_ts = 0;
            for (const auto& t : ticks) {
                if (t.timestamp < signal_time_limit) continue;
                if (!entered) {
                    // ENTRY logic: hit entry_p BEFORE hitting tp_p or sl_p
                    if ((direction == 1 && t.price >= tp_p) || (direction == -1 && t.price <= tp_p) ||
                        (direction == 1 && t.price <= sl_p) || (direction == -1 && t.price >= sl_p)) {
                        finished = true; break; // Failed "race": Target or Stop hit before Entry
                    }
                    if ((direction == 1 && t.price <= entry_p) || (direction == -1 && t.price >= entry_p)) {
                        entered = true; entry_ts = t.timestamp;
                    }
                } else {
                    // EXIT logic
                    if ((direction == 1 && t.price >= tp_p) || (direction == -1 && t.price <= tp_p)) {
                        double win = abs(tp_p - entry_p) / 0.25; total_tp_ticks += win; tp_count++;
                        cout << "Entered " << (direction == 1 ? "UP" : "BELOW") << " @ " << entry_ts << " Result: TP (" << win << " ticks)" << endl;
                        finished = true; break;
                    } else if ((direction == 1 && t.price <= sl_p) || (direction == -1 && t.price >= sl_p)) {
                        double loss = abs(sl_p - entry_p) / 0.25; total_sl_ticks += loss; sl_count++;
                        cout << "Entered " << (direction == 1 ? "UP" : "BELOW") << " @ " << entry_ts << " Result: SL (-" << loss << " ticks)" << endl;
                        finished = true; break;
                    }
                }
            }
            if (!finished) neutral_days++;
        } else neutral_days++;
    };

    while (getline(file, line)) {
        if (line.empty()) continue;
        stringstream ss(line); string ts_s, pr_s, vol_s;
        getline(ss, ts_s, ';'); getline(ss, pr_s, ';'); getline(ss, vol_s, ';');
        long long ts = stoll(ts_s); long long date = ts / 1000000000LL;
        if (date != current_date && current_date != -1) { process_day(daily_ticks); daily_ticks.clear(); }
        current_date = date; daily_ticks.push_back({ts, stod(pr_s), stoi(vol_s)});
    }
    process_day(daily_ticks);

    cout << "\n--- Strategy Results (Single Candle) ---" << endl;
    cout << "Sum TP: " << tp_count << " | Sum SL: " << sl_count << " | Neutral: " << neutral_days << endl;
    cout << "Winrate: " << fixed << setprecision(2) << (double)tp_count / (tp_count + sl_count) * 100 << "%" << endl;
    cout << "Profit: " << total_tp_ticks - total_sl_ticks << " ticks" << endl;
}

int main() { run_backtest(); return 0; }