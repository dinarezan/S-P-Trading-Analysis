#include <iostream>
#include <fstream>
#include <string>
#include <vector>
#include <map>
#include <iomanip>
#include <filesystem>

using namespace std;

struct Candle {
    long long timestamp; // Start of candle: YYYYMMDDhhmm00000
    double open, high, low, close;
    long long volume;
    map<double, long long> priceVolume;
};

// Converts YYYYMMDDhhmmsssss to minutes since 09:30
int getMinutesFromOpen(long long ts) {
    int hhmm = (ts / 100000) % 10000;
    int hh = hhmm / 100;
    int mm = hhmm % 100;
    return (hh * 60 + mm) - (9 * 60 + 30);
}

// Converts minutes from 09:30 back to hhmm00000 format
long long minutesToHHMM(int totalMinutes) {
    int hh = (totalMinutes + 570) / 60;
    int mm = (totalMinutes + 570) % 60;
    return (long long)(hh * 100 + mm) * 100000;
}

void processDay(vector<Candle>& candles, ofstream& candleFile, ofstream& pocFile, int timeframe) {
    if (candles.empty()) return;

    long long maxVol = -1;
    int maxIdx = -1;

    // 1. Determine the boundary to completely ignore the last candle
    int lastIdx = (int)candles.size() - 1;

    for (int i = 0; i < (int)candles.size(); ++i) {
        // Always write every candle to the candle CSV file [cite: 14, 16]
        candleFile << candles[i].timestamp << ";" << fixed << setprecision(2) 
                   << candles[i].open << ";" << candles[i].high << ";" 
                   << candles[i].low << ";" << candles[i].close << ";" 
                   << candles[i].volume << "\n";

        // 2. Search for highest volume but ignore the LAST index entirely
        if (i < lastIdx && candles[i].volume > maxVol) {
            maxVol = candles[i].volume;
            maxIdx = i;
        }
    }

    // 3. Check the winner: If maxIdx is 0 (9:30 candle), write nothing [cite: 20]
    // If maxIdx > 0, find and write the POC [cite: 21, 24]
    if (maxIdx > 0) { 
        double pocPrice = 0;
        long long topPriceVol = -1;

        // Calculate volume at each price level within the winning candle [cite: 22, 23]
        for (auto const& [price, vol] : candles[maxIdx].priceVolume) {
            if (vol > topPriceVol) {
                topPriceVol = vol;
                pocPrice = price;
            }
        }

        // Timestamp must be the END of the candle [cite: 25, 26]
        long long dayPart = (candles[maxIdx].timestamp / 1000000000) * 1000000000;
        int currentMins = getMinutesFromOpen(candles[maxIdx].timestamp);
        long long endTimestamp = dayPart + minutesToHHMM(currentMins + timeframe);

        // Write to Volume_timeframe_min_POCs.csv in the Levels folder [cite: 17, 27]
        if (topPriceVol >= 1500) {
            pocFile << endTimestamp << ";" << fixed << setprecision(2) << pocPrice << "\n";
            cout << "POC Exported - End TS: " << endTimestamp 
                << " | Price: " << pocPrice 
                << " | Candle Volume: " << candles[maxIdx].volume 
                << " | POC Volume: " << topPriceVol << endl;
        }
        
    } else if (maxIdx == 0) {
        // If the 9:30 candle was the highest, we do nothing for this day [cite: 20]
        cout << "Day Ignored: Highest volume was the 09:30 candle." << endl;
    }
}

int main() {
    int timeframe;
    cout << "Enter timeframe (min): ";
    cin >> timeframe;

    ifstream file("RTH_Yearly_Tick_Data.csv");
    ofstream cOut(to_string(timeframe) + "_min_candles.csv");
    //filesystem::create_directory("Levels");
    ofstream pOut("Levels/Volume_" + to_string(timeframe) + "_min_POCs.csv");
    if (!cOut || !pOut) {
        return 1;}
    string line;
    long long currentDay = -1;
    vector<Candle> dayCandles;

    while (getline(file, line)) {
        // Faster parsing than stringstream for 200M lines
        size_t pos1 = line.find(';');
        size_t pos2 = line.find(';', pos1 + 1);

        long long ts = stoll(line.substr(0, pos1));
        double price = stod(line.substr(pos1 + 1, pos2 - pos1 - 1));
        int vol = stoi(line.substr(pos2 + 1));

        long long day = ts / 1000000000;
        if (day != currentDay) {
            processDay(dayCandles, cOut, pOut, timeframe); // This needs the 'timeframe' logic inside
            dayCandles.clear();
            currentDay = day;
        }

        int minsFromOpen = getMinutesFromOpen(ts);
        int candleIdx = minsFromOpen / timeframe;
        long long candleStartTS = (day * 1000000000) + minutesToHHMM(candleIdx * timeframe);

        if (dayCandles.empty() || dayCandles.back().timestamp != candleStartTS) {
            dayCandles.push_back({candleStartTS, price, price, price, price, 0, {}});
        }

        Candle& c = dayCandles.back();
        c.high = max(c.high, price);
        c.low = min(c.low, price);
        c.close = price;
        c.volume += vol;
        c.priceVolume[price] += vol;
    }
    processDay(dayCandles, cOut, pOut, timeframe); // Process final day

    return 0;
}