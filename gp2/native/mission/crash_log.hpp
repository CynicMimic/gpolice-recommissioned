#pragma once
#include <filesystem>
#include <string>
namespace woj::mission {
// Main-thread publication; the fatal-signal path never calls GL or allocates.
void install_crash_log(const std::filesystem::path& path);
// Pass a string literal for the current main-thread operation.
void crash_operation(const char* literal);
void crash_window(const std::string& text);
void crash_launch(const std::string& text);
void crash_activity(const std::string& text);
void graphics_diagnostic(const std::string& text);
void log_fatal_error(const char* text);
}
