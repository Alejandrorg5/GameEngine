#include "Importer.h"
#include <iostream>

int main() {
    Importer importer(std::filesystem::current_path());
    if (!importer.Scan()) {
        std::cerr << importer.error << '\n';
        return 1;
    }
    std::cout << importer.assets.size() << " assets ready\n";
}
