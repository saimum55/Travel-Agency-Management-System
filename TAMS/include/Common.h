// Common.h - helpers shared by every module: text handling, console input,
// calendar dates and writing documents to disk.
#pragma once

#include <cstddef>
#include <string>
#include <vector>

namespace tams {

// Every date in TAMS is stored as the number of days since 1970-01-01.
// Date arithmetic (durations, deadlines, overlaps) then becomes plain integer maths.
using Day = long long;

// Thrown when the user types 0 inside a multi-step form to go back to the menu.
// The menu loop catches it, so the user returns to where they were.
struct GoBack {};

// ----- text helpers -----
std::string trim(const std::string& s);
std::string toUpper(std::string s);
std::string join(const std::vector<std::string>& items, const std::string& sep = ", ");
std::vector<std::string> splitCsv(const std::string& text);
std::string padRight(const std::string& s, std::size_t width);
std::string padLeft(const std::string& s, std::size_t width);
std::string formatAmount(double value);   // two decimals, e.g. 19800.00
double round2(double value);              // rounds money to two decimals

// ----- console input -----
// The caller includes any trailing ": " in the prompt, except readChoice,
// which adds its own "(0 = back)" hint.
std::string readLine(const std::string& prompt);            // exits cleanly when input ends
std::string readRequired(const std::string& prompt);        // asks again until not empty
int readInt(const std::string& prompt, int lo, int hi);     // lo = 0 lets the user pick 0
int readChoice(const std::string& prompt, int lo, int hi);  // typing 0 throws GoBack
double readAmount(const std::string& prompt, double minimum);
bool yesNo(const std::string& prompt);                      // y/n question

// ----- dates (Howard Hinnant's day-count algorithm) -----
Day daysFromCivil(int year, int month, int day);
std::string formatDay(Day day);                 // "YYYY-MM-DD"
bool parseDate(const std::string& text, Day& out);
Day today();
Day readDate(const std::string& label);         // any valid YYYY-MM-DD
Day readFutureDate(const std::string& label);   // valid and not in the past

// ----- time and files -----
std::string timestamp();                        // "YYYY-MM-DD HH:MM:SS"
// Shows a document (invoice, receipt, itinerary) on screen. Nothing is written to disk.
void showDocument(const std::string& text);

// Holds the screen until the user presses ENTER, so they can go back to the menu.
void pressEnterToGoBack();

}  // namespace tams
