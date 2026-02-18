#include <iostream>
#include <fstream>
#include <string>
#include <sstream>
#include <map>
#include <vector>
#include <algorithm>
#include <cmath>

// --- CONFIGURATION PARAMETERS ---
const std::string START_TIME = "0930";       // [cite: 18]
const std::string END_TIME   = "1600";       // [cite: 18, 21]
const long long VOLUME_THRESHOLD = 200000;   // [cite: 24, 25]
const double VALUE_AREA_PERCENT = 0.70;      // 70% Value Area
const std::string INPUT_FILE = "RTH_Yearly_Tick_Data.csv"; // [cite: 16]
// --------------------------------

struct VolumeLevel {
    double price;
    long long volume;
};

void processDayValueArea(const std::string& date, std::map<std::string, long long>& profile, 
                         std::ofstream& fPOC, std::ofstream& fVAH, std::ofstream& fVAL) {
    if (profile.empty()) return;

    long long totalVolume = 0;
    std::vector<VolumeLevel> sortedProfile;
    for (auto const& [priceStr, vol] : profile) {
        double p = std::stod(priceStr);
        sortedProfile.push_back({p, vol});
        totalVolume += vol;
    }

    // [cite: 23] Skip if below threshold
    if (totalVolume < VOLUME_THRESHOLD) return;

    // Sort profile by price ascending
    std::sort(sortedProfile.begin(), sortedProfile.end(), [](const VolumeLevel& a, const VolumeLevel& b) {
        return a.price < b.price;
    });

    // 1. Find POC [cite: 19, 22]
    int pocIdx = 0;
    long long maxVol = -1;
    for (int i = 0; i < sortedProfile.size(); ++i) {
        if (sortedProfile[i].volume > maxVol) {
            maxVol = sortedProfile[i].volume;
            pocIdx = i;
        }
    }

    // 2. Calculate Value Area (70%)
    long long targetVol = static_cast<long long>(totalVolume * VALUE_AREA_PERCENT);
    long long currentVaVol = sortedProfile[pocIdx].volume;
    int lowIdx = pocIdx;
    int highIdx = pocIdx;

    while (currentVaVol < targetVol && (lowIdx > 0 || highIdx < sortedProfile.size() - 1)) {
        long long volBelow = (lowIdx > 0) ? sortedProfile[lowIdx - 1].volume : -1;
        long long volAbove = (highIdx < sortedProfile.size() - 1) ? sortedProfile[highIdx + 1].volume : -1;

        if (volAbove >= volBelow) {
            highIdx++;
            currentVaVol += sortedProfile[highIdx].volume;
        } else {
            lowIdx--;
            currentVaVol += sortedProfile[lowIdx].volume;
        }
    }

    // 3. Output Results [cite: 20, 21, 22, 27]
    std::string timestamp = date + END_TIME + "00000";
    std::string pocPrice = std::to_string(sortedProfile[pocIdx].price);
    // Remove trailing zeros for clean price output
    pocPrice.erase(pocPrice.find_last_not_of('0') + 1, std::string::npos);
    if(pocPrice.back() == '.') pocPrice.pop_back();

    std::string vahPrice = std::to_string(sortedProfile[highIdx].price);
    std::string valPrice = std::to_string(sortedProfile[lowIdx].price);

    fPOC << timestamp << "," << pocPrice << "\n";
    fVAH << timestamp << "," << vahPrice << "\n";
    fVAL << timestamp << "," << valPrice << "\n";

    //  Terminal Feedback
    std::cout << "TS: " << timestamp 
              << " | POC: " << pocPrice 
              << " | VAH: " << vahPrice 
              << " | VAL: " << valPrice 
              << " | Vol: " << totalVolume << std::endl;
}

int main() {
    std::ifstream inFile(INPUT_FILE); // [cite: 28]
    std::ofstream fPOC("RTH_POC.csv"), fVAH("RTH_VAH.csv"), fVAL("RTH_VAL.csv");

    if (!inFile.is_open()) return 1;

    std::string line, lastDate = "";
    std::map<std::string, long long> volumeProfile;

    while (std::getline(inFile, line)) {
        if (line.empty()) continue;
        std::stringstream ss(line);
        std::string ts, price, vol;
        
        std::getline(ss, ts, ';');
        std::getline(ss, price, ';');
        std::getline(ss, vol, ';');

        std::string datePart = ts.substr(0, 8);
        std::string timePart = ts.substr(8, 4);

        if (datePart != lastDate && !lastDate.empty()) {
            processDayValueArea(lastDate, volumeProfile, fPOC, fVAH, fVAL);
            volumeProfile.clear();
        }
        lastDate = datePart;

        if (timePart >= START_TIME && timePart < END_TIME) {
            volumeProfile[price] += std::stoll(vol);
        }
    }
    processDayValueArea(lastDate, volumeProfile, fPOC, fVAH, fVAL);

    return 0;
}