#include <iostream>
#include <fstream>
#include <string>
#include <vector>
#include <filesystem>
#include <sstream>
#include <algorithm>

namespace fs = std::filesystem;

int getNYOffset(int year, int month, int day) {
    if (year == 2025 && month < 3) return 5;
    if (year == 2025 && month == 3 && day < 9) return 5;
    if (year == 2025 && month >= 3 && month < 11) {
        if (month == 3 && day < 9) return 5; 
        return 4;
    }
    if (year == 2025 && month == 11 && day < 2) return 4;
    return 5; 
}

void processFile(const fs::path& filePath, std::ofstream& outFile) {
    std::ifstream inFile(filePath);
    std::string line;

    while (std::getline(inFile, line)) {
        if (line.empty()) continue;
        
        std::stringstream ss(line);
        std::string side, price, vol, rawTs;

        std::getline(ss, side, ';');  // [cite: 5, 9]
        std::getline(ss, price, ';'); // [cite: 11]
        std::getline(ss, vol, ';');   // [cite: 13]
        std::getline(ss, rawTs, ';'); // [cite: 6]

        if (side != "Buy" && side != "Sell") continue; // 

                // 1. Parse UTC components
        int y  = std::stoi(rawTs.substr(0, 4));
        int m  = std::stoi(rawTs.substr(5, 2));
        int d  = std::stoi(rawTs.substr(8, 2));
        int hh = std::stoi(rawTs.substr(11, 2));
        int mm = std::stoi(rawTs.substr(14, 2)); // Minutes (no adjustment needed)
        std::string ss_sss = rawTs.substr(17, 2) + rawTs.substr(20, 3);

        // 2. Simple hour subtraction for New York time
        int offset = getNYOffset(y, m, d);
        int adjHH = hh - offset;

        // 3. RTH Filter (09:30 included to 16:00 excluded)
        if ((adjHH > 9 || (adjHH == 9 && mm >= 30)) && adjHH < 16) {
            char buf[18];
            // Use original y, m, d and mm with the new adjHH
            snprintf(buf, sizeof(buf), "%04d%02d%02d%02d%02d%s", y, m, d, adjHH, mm, ss_sss.c_str());
            outFile << buf << ";" << price << ";" << vol << "\n";
        }
    }
}

int main() {
    std::string inputPath = "E:\\ES Historical data\\"; // [cite: 1]
    std::string outputPath = "RTH_Yearly_Tick_Data.csv"; // [cite: 7]

    std::vector<fs::path> files;
    for (const auto& entry : fs::directory_iterator(inputPath)) {
        if (entry.path().extension() == ".csv") files.push_back(entry.path()); // [cite: 1]
    }
    std::sort(files.begin(), files.end()); // [cite: 4, 8]

    std::ofstream outFile(outputPath);
    for (const auto& f : files) {
        std::cout << "Processing: " << f.filename() << std::endl; // [cite: 14]
        processFile(f, outFile);
    }
    return 0;
}