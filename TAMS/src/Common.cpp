// Common.cpp - implementation of the shared helpers declared in Common.h.
#include "Common.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <ctime>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>

using namespace std;

namespace tams {

// ===========================================================================
// Text helpers
// ===========================================================================

string trim(const string& s) {
    const auto first = s.find_first_not_of(" \t\r\n");
    if (first == string::npos) return "";
    const auto last = s.find_last_not_of(" \t\r\n");
    return s.substr(first, last - first + 1);
}

string toUpper(string s) {
    transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(toupper(c)); });
    return s;
}

string join(const vector<string>& items, const string& sep) {
    string out;
    for (size_t i = 0; i < items.size(); ++i) out += (i ? sep : "") + items[i];
    return out;
}

vector<string> splitCsv(const string& text) {
    vector<string> out;
    istringstream in(text);
    string item;
    while (getline(in, item, ',')) {
        item = trim(item);
        if (!item.empty()) out.push_back(item);
    }
    return out;
}

string padRight(const string& s, size_t width) {
    return s.size() >= width ? s : s + string(width - s.size(), ' ');
}

string padLeft(const string& s, size_t width) {
    return s.size() >= width ? s : string(width - s.size(), ' ') + s;
}

string formatAmount(double value) {
    ostringstream out;
    out << fixed << setprecision(2) << value;
    return out.str();
}

double round2(double value) { return std::round(value * 100.0) / 100.0; }

// ===========================================================================
// Console input
// ===========================================================================

string readLine(const string& prompt) {
    cout << prompt << flush;
    string line;
    if (!getline(cin, line)) {
        cout << "\nInput closed. Exiting.\n";
        exit(0);
    }
    return trim(line);
}

string readRequired(const string& prompt) {
    while (true) {
        const string s = readLine(prompt);
        if (!s.empty()) return s;
        cout << "  This field is required.\n";
    }
}

int readInt(const string& prompt, int lo, int hi) {
    while (true) {
        istringstream in(readLine(prompt));
        int value = 0;
        char extra = 0;
        if (in >> value && !(in >> extra) && value >= lo && value <= hi) return value;
        cout << "  Enter a whole number from " << lo << " to " << hi << ".\n";
    }
}

// Like readInt, but typing 0 means "go back" and throws GoBack.
int readChoice(const string& prompt, int lo, int hi) {
    while (true) {
        istringstream in(readLine(prompt + " (0 = back): "));
        int value = 0;
        char extra = 0;
        if (in >> value && !(in >> extra)) {
            if (value == 0) throw GoBack();
            if (value >= lo && value <= hi) return value;
        }
        cout << "  Enter a number from " << lo << " to " << hi << ", or 0 to go back.\n";
    }
}

double readAmount(const string& prompt, double minimum) {
    while (true) {
        istringstream in(readLine(prompt));
        double value = 0;
        char extra = 0;
        if (in >> value && !(in >> extra) && value >= minimum) return value;
        cout << "  Enter a number of at least " << minimum << ".\n";
    }
}

bool yesNo(const string& prompt) {
    const string answer = readLine(prompt + " (y/n): ");
    return !answer.empty() && tolower(static_cast<unsigned char>(answer[0])) == 'y';
}

// ===========================================================================
// Dates
// ===========================================================================

Day daysFromCivil(int y, int m, int d) {
    y -= m <= 2;
    const Day era = (y >= 0 ? y : y - 399) / 400;
    const Day yoe = y - era * 400;
    const Day mp = (m + 9) % 12;
    const Day doy = (153 * mp + 2) / 5 + d - 1;
    const Day doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + doe - 719468;
}

string formatDay(Day z) {
    z += 719468;
    const Day era = (z >= 0 ? z : z - 146096) / 146097;
    const Day doe = z - era * 146097;
    const Day yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    const Day doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    const Day mp = (5 * doy + 2) / 153;
    const Day d = doy - (153 * mp + 2) / 5 + 1;
    const Day m = mp < 10 ? mp + 3 : mp - 9;
    const Day y = yoe + era * 400 + (m <= 2);
    ostringstream out;
    out << setfill('0') << setw(4) << y << '-' << setw(2) << m << '-' << setw(2) << d;
    return out.str();
}

// Accepts only real calendar dates such as 2027-02-28; rejects 2027-02-31.
bool parseDate(const string& text, Day& out) {
    istringstream in(text);
    int y = 0, m = 0, d = 0;
    char s1 = 0, s2 = 0;
    if (!(in >> y >> s1 >> m >> s2 >> d) || s1 != '-' || s2 != '-') return false;
    if (y < 2000 || y > 2100 || m < 1 || m > 12 || d < 1 || d > 31) return false;
    out = daysFromCivil(y, m, d);
    return formatDay(out) == text;
}

Day today() {
    const time_t now = time(nullptr);
    const tm* local = localtime(&now);
    return daysFromCivil(local->tm_year + 1900, local->tm_mon + 1, local->tm_mday);
}

Day readDate(const string& label) {
    while (true) {
        Day d = 0;
        if (parseDate(readLine(label + " (YYYY-MM-DD): "), d)) return d;
        cout << "  Invalid date. Use the format YYYY-MM-DD.\n";
    }
}

Day readFutureDate(const string& label) {
    while (true) {
        const Day d = readDate(label);
        if (d >= today()) return d;
        cout << "  The date cannot be in the past.\n";
    }
}

// ===========================================================================
// Time and files
// ===========================================================================

string timestamp() {
    char buffer[32];
    const time_t now = time(nullptr);
    strftime(buffer, sizeof buffer, "%Y-%m-%d %H:%M:%S", localtime(&now));
    return buffer;
}

void showDocument(const string& text) {
    cout << "  " << string(66, '-') << '\n' << text << "  " << string(66, '-') << '\n';
}

void pressEnterToGoBack() { readLine("\n  Press ENTER to go back... "); }

}  // namespace tams
