#include "player_entry.hpp"

// No campaign dispatcher or menu fallback on the editor path.
int main(int argc, char** argv) {
    return woj::mission::custom_entry(argc, argv);
}
