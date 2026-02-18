#include <iostream>
#include <fstream>
#include <algorithm>

int main() {
    std::ifstream file("RTH_Yearly_Tick_Data.csv");
    // Count the number of '\n' characters in the file
    long long lineCount = std::count(std::istreambuf_iterator<char>(file), 
                                    std::istreambuf_iterator<char>(), '\n');
    
    std::cout << "Total rows: " << lineCount << std::endl;
    return 0;
}