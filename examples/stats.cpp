#include "fileIndexer.hpp"
#include <iostream>

int main() {
    ProjectIndex index;
    
    // Use default config.lua in current directory
    index.build("C:\\MyProject", 4);
    
    // Or specify a custom config path
    // index.build("C:\\MyProject", 4, "C:\\path\\to\\my\\config.lua");
    
    index.printStats();
    return 0;
}