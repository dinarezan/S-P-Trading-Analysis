#include <iostream>
#include <fstream>
#include <string>
#include <vector>
#include <filesystem>
#include <iomanip>
#include <algorithm>
#include <ctime>
#include <charconv>

namespace fs = std::filesystem;

// ================= USER SETTINGS =================
const bool RTH_ONLY = true;          // true: 09:30-16:00 | false: Full Session
const int RTH_START_HM = 930;        // 9:30 AM (Decimal 930 is correct)
const int RTH_END_HM = 1600;         // 4:00 PM
// =================================================

struct DayData {
    std::string timestamp; 
    double open, high, low, close, eq;
};

// DST Logic for Feb 2025 - Feb 2026
inline int getUTCOffset(int y, int m, int d) {
    if (m > 3 && m < 11) return -4; 
    if (m == 3 && d >= 9) return -4; 
    if (m == 11 && d < 2) return -4; 
    return -5;
}

// Logic to determine the CME Trading Day label
std::string calculateTradingDay(int y, int mon, int d, int h) {
    int offset = getUTCOffset(y, mon, d);
    std::tm t = {0};
    t.tm_year = y - 1900;
    t.tm_mon = mon - 1;
    t.tm_mday = d;
    t.tm_hour = h + offset;
    std::mktime(&t); 

    // For Full Session, 18:00 starts the next trading day
    if (!RTH_ONLY && t.tm_hour >= 18) {
        t.tm_mday += 1;
        std::mktime(&t);
    }

    char buf[16];
    snprintf(buf, sizeof(buf), "%04d%02d%02d", t.tm_year + 1900, t.tm_mon + 1, t.tm_mday);
    return std::string(buf);
}

int main() {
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
    bool hasDataForDay = false;

    std::cout << "Starting OHLCEQ Generation..." << std::endl;
    std::cout << "Mode: " << (RTH_ONLY ? "RTH Session (09:30-16:00)" : "Full Session (18:00-17:00)") << std::endl;

    for (const auto& file : files) {
        std::cout << "Processing: " << file.filename() << std::endl;
        std::ifstream f(file, std::ios::binary);
        std::string line;
        std::getline(f, line); // Skip Header

        while (std::getline(f, line)) {
            if (line.empty()) continue;

            // Fast find semicolons
            size_t p1 = line.find(';');
            size_t p2 = line.find(';', p1 + 1);
            size_t p3 = line.find(';', p2 + 1);

            // Fast Price Parsing
            double price;
            std::from_chars(line.data() + p1 + 1, line.data() + p2, price);

            // Fast Time Parsing (Manual index access)
            const char* ts = line.data() + p3 + 1;
            int y = (ts[0]-'0')*1000 + (ts[1]-'0')*100 + (ts[2]-'0')*10 + (ts[3]-'0');
            int mon = (ts[5]-'0')*10 + (ts[6]-'0');
            int d = (ts[8]-'0')*10 + (ts[9]-'0');
            int h = (ts[11]-'0')*10 + (ts[12]-'0');
            int min = (ts[14]-'0')*10 + (ts[15]-'0');

            // Determine Local Time for RTH Filtering
            int offset = getUTCOffset(y, mon, d);
            int localH = h + offset;
            if (localH < 0) localH += 24; 
            int currentTimeHM = localH * 100 + min;

            if (RTH_ONLY) {
                if (currentTimeHM < RTH_START_HM || currentTimeHM >= RTH_END_HM) continue;
            }

            std::string tradeDay = calculateTradingDay(y, mon, d, h);

            // New trading day detection
            if (!currentDay.empty() && tradeDay != currentDay && hasDataForDay) {
                double eq = (dHigh + dLow) / 2.0;
                dailyResults.push_back({currentDay + "160000000", dOpen, dHigh, dLow, dClose, eq});
                
                std::cout << "Done: " << currentDay 
                          << " | O: " << std::fixed << std::setprecision(2) << dOpen 
                          << " H: " << dHigh << " L: " << dLow << " C: " << dClose 
                          << " EQ: " << eq << std::endl;
                
                dHigh = -1e9; dLow = 1e9;
                hasDataForDay = false;
            }

            if (!hasDataForDay) {
                dOpen = price;
                hasDataForDay = true;
            }
            
            currentDay = tradeDay;
            if (price > dHigh) dHigh = price;
            if (price < dLow) dLow = price;
            dClose = price;
        }
    }

    // Capture final day
    if (hasDataForDay) {
        double eq = (dHigh + dLow) / 2.0;
        dailyResults.push_back({currentDay + "160000000", dOpen, dHigh, dLow, dClose, eq});
        std::cout << "Done: " << currentDay << " | O: " << dOpen << " H: " << dHigh << " L: " << dLow << " C: " << dClose << " EQ: " << eq << std::endl;
    }

    // Export files
    std::string prefix = RTH_ONLY ? "RTH_" : "";
    std::string names[] = {"Open", "High", "Low", "Close", "Equilibrium"};
    for (const auto& name : names) {
        std::ofstream out(outPath + prefix + name + ".csv");
        for (const auto& r : dailyResults) {
            double val = (name == "Open") ? r.open : (name == "High") ? r.high : 
                         (name == "Low") ? r.low : (name == "Close") ? r.close : r.eq;
            out << r.timestamp << ";" << std::fixed << std::setprecision(2) << val << "\n";
        }
    }

    std::cout << "\nSuccess! Saved " << dailyResults.size() << " days to " << outPath << std::endl;
    return 0;
}