// main.cpp - entry point of the Tour Agency Management System (TAMS).
#include <iostream>

#include "TamsApp.h"

int main() {
    std::cout << "=====================================================\n"
              << "        TOUR AGENCY MANAGEMENT SYSTEM (TAMS)\n"
              << "=====================================================\n";
    tams::TamsApp app;
    app.run();
    return 0;
}
