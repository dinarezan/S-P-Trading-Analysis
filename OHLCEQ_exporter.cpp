#include <iostream>
#include <fstream>
#include <string>
#include <vector>
#include <filesystem>
#include <iomanip>
#include <algorithm>
#include <ctime>
#include <charconv> // For fast primitive parsing

namespace fs = std::filesystem;

struct DayData {
    std::string timestamp; 
    double open, high, low, close, eq;
};

// Precise DST logic for 2025-2026 [cite: 10]
inline int getUTCOffset(int y, int m, int d) {
    if (m > 3 && m < 11) return -4; 
    if (m == 3 && d >= 9) return -4; 
    if (m == 11 && d < 2) return -4; 
    return -5;
}

// Fast calculation of trading day using standard C library functions [cite: 8, 11]
std::string calculateTradingDay(int y, int m, int d, int h) {
    int offset = getUTCOffset(y, m, d);
    std::tm t = {0};
    t.tm_year = y - 1900;
    t.tm_mon = m - 1;
    t.tm_mday = d;
    t.tm_hour = h + offset;
    std::mktime(&t); 

    if (t.tm_hour >= 18) { // Session starts at 18:00 [cite: 11]
        t.tm_mday += 1;
        std::mktime(&t);
    }

    char buf[16];
    snprintf(buf, sizeof(buf), "%04d%02d%02d", t.tm_year + 1900, t.tm_mon + 1, t.tm_mday);
    return std::string(buf);
}

int main() {
    // Speed optimization: Sync with stdio turned off
    std::ios_base::sync_with_stdio(false);
    std::cin.tie(NULL);

    std::string inPath = "E:\\ES Historical data\\";
    std::string outPath = "Levels\\";
    
    std::vector<fs::path> files;
    for (const auto& entry : fs::directory_iterator(inPath)) {
        if (entry.path().extension() == ".csv") files.push_back(entry.path());
    }
    std::sort(files.begin(), files.end());

    std::vector<DayData> dailyResults;
    std::string currentDay = "";
    double dOpen = -1, dHigh = -1e9, dLow = 1e9, dClose = -1;

    for (const auto& file : files) {
        std::cout << "Processing: " << file.filename() << std::endl;
        std::ifstream f(file, std::ios::binary); // Binary mode for faster reads
        std::string line;

        std::getline(f, line); // Skip header

        while (std::getline(f, line)) {
            if (line.empty()) continue;

            // Manual splitting is much faster than stringstream 
            size_t firstSemi = line.find(';');
            size_t secondSemi = line.find(';', firstSemi + 1);
            size_t thirdSemi = line.find(';', secondSemi + 1);

            // Column 2: Price [cite: 6]
            std::string_view priceStr(line.data() + firstSemi + 1, secondSemi - firstSemi - 1);
            double price = std::stod(std::string(priceStr)); 

            // Column 4: Timestamp "YYYY-MM-DD hh:mm:ss.sss" [cite: 7]
            std::string_view ts = line.substr(thirdSemi + 1);
            int y = (ts[0]-'0')*1000 + (ts[1]-'0')*100 + (ts[2]-'0')*10 + (ts[3]-'0');
            int mon = (ts[5]-'0')*10 + (ts[6]-'0');
            int d = (ts[8]-'0')*10 + (ts[9]-'0');
            int h = (ts[11]-'0')*10 + (ts[12]-'0');

            std::string tradeDay = calculateTradingDay(y, mon, d, h);

            if (!currentDay.empty() && tradeDay != currentDay) {
                double eq = (dHigh + dLow) / 2.0;
                dailyResults.push_back({currentDay + "170000000", dOpen, dHigh, dLow, dClose, eq});

                std::cout << "Done: " << currentDay << " | Open: " << dOpen << " | High: " << dHigh << " | Low: "
                 << dLow << " | Close: " << dClose << " | Eq: " << eq << std::endl;
                dHigh = -1e9; dLow = 1e9;
            }

            if (tradeDay != currentDay) dOpen = price;
            currentDay = tradeDay;
            if (price > dHigh) dHigh = price;
            if (price < dLow) dLow = price;
            dClose = price;
        }
    }

    if (!currentDay.empty()) {
        dailyResults.push_back({currentDay + "170000000", dOpen, dHigh, dLow, dClose, (dHigh + dLow) / 2.0});
    }

    // Fast output [cite: 13, 16]
    const std::string names[] = {"Open", "High", "Low", "Close", "Equilibrium"};
    for (const auto& name : names) {
        std::ofstream out(outPath + name + ".csv");
        for (const auto& r : dailyResults) {
            double val = (name == "Open") ? r.open : (name == "High") ? r.high : 
                         (name == "Low") ? r.low : (name == "Close") ? r.close : r.eq;
            out << r.timestamp << ";" << std::fixed << std::setprecision(2) << val << "\n";
        }
    }

    return 0;
}