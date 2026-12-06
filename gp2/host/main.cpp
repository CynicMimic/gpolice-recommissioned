#include "session.hpp"
#include <iostream>

int main(int argc, char **argv) {
    if (argc != 8) {
        std::cerr << "Use the project's ./play launcher.\n";
        return 2;
    }
    try {
        Paths paths{argv[1], argv[2], argv[3], argv[4], argv[5], argv[6], std::string(argv[7]) == "handoff"};
        return Session(std::move(paths)).run();
    } catch (const std::exception &error) {
        std::cerr << "Weapons of Justice: " << error.what() << '\n';
        return 1;
    }
}
