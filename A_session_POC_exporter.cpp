#include <iostream>
#include <fstream>
#include <string>
#include <sstream>
#include <map>
#include <algorithm>

// --- CONFIGURATION PARAMETERS ---
const std::string START_TIME = "0930";       // [cite: 18]
const std::string END_TIME   = "1000";       // [cite: 18]
const long long VOLUME_THRESHOLD = 100000;   // [cite: 24, 25]
const std::string INPUT_FILE = "RTH_Yearly_Tick_Data.csv"; // [cite: 16]
const std::string OUTPUT_FILE = "A_session_POC.csv";       // [cite: 20]
// --------------------------------

void processEndOfDay(const std::string& date, std::map<std::string, long long>& profile, std::ofstream& outFile) {
    if (profile.empty()) return;

    long long maxVolume = -1;
    std::string pocPrice = "";
    long long totalSessionVolume = 0;

    // Iterate through the profile to find the Price with most volume [cite: 19, 22]
    for (auto const& [price, volume] : profile) {
        totalSessionVolume += volume;
        if (volume > maxVolume) {
            maxVolume = volume;
            pocPrice = price;
        }
    }

    if (totalSessionVolume >= VOLUME_THRESHOLD) { 
        std::string finalTimestamp = date + END_TIME + "00000";
        
        // Write to file: comma delimited, no headers [cite: 22, 27]
        outFile << finalTimestamp << "," << pocPrice << "\n";
        
        // Terminal feedback 
        std::cout << "POC Found - Timestamp: " << finalTimestamp 
                  << " | Price: " << pocPrice 
                  << " | Vol: " << maxVolume << std::endl;
    }
}

int main() {
    std::ifstream inFile(INPUT_FILE);
    std::ofstream outFile(OUTPUT_FILE);

    if (!inFile.is_open()) {
        std::cerr << "Error: Could not open " << INPUT_FILE << std::endl;
        return 1;
    }

    std::string line;
    std::string lastDate = "";
    std::map<std::string, long long> volumeProfile;

    std::cout << "Starting POC Calculation (Threshold: " << VOLUME_THRESHOLD << ")..." << std::endl;

    while (std::getline(inFile, line)) { // Efficient line-by-line reading 
        if (line.empty()) continue;

        std::stringstream ss(line);
        std::string fullTimestamp, price, volumeStr;

        // Parse: YYYYMMDDhhmmsssss;Price;Volume [cite: 10, 11, 13]
        std::getline(ss, fullTimestamp, ';');
        std::getline(ss, price, ';');
        std::getline(ss, volumeStr, ';');

        std::string datePart = fullTimestamp.substr(0, 8);
        std::string timePart = fullTimestamp.substr(8, 4);

        // Detect new day to process the previous day's profile [cite: 20]
        if (datePart != lastDate && !lastDate.empty()) {
            processEndOfDay(lastDate, volumeProfile, outFile);
            volumeProfile.clear();
        }

        lastDate = datePart;

        // Accumulate volume only if within the defined time slot [cite: 18, 19]
        if (timePart >= START_TIME && timePart < END_TIME) {
            try {
                volumeProfile[price] += std::stoll(volumeStr);
            } catch (...) { continue; }
        }
    }

    // Process the final day in the file
    processEndOfDay(lastDate, volumeProfile, outFile);

    inFile.close();
    outFile.close();
    
    std::cout << "Finished. Results saved to " << OUTPUT_FILE << std::endl;
    return 0;
}