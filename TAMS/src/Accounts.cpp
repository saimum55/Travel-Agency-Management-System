// Accounts.cpp - account management, roles and the profile,
// passport number and travel history.
#include "TamsApp.h"
#include "Security.h"

#include <ctime>
#include <iostream>

using namespace std;

namespace tams {

bool TamsApp::usernameTaken(const string& name) {
    for (const auto& entry : users)
        if (entry.second.username == name) return true;
    return false;
}

User* TamsApp::findUserByName(const string& name) {
    for (auto& entry : users)
        if (entry.second.username == name) return &entry.second;
    return nullptr;
}

// a passport number belongs to one account only.
bool TamsApp::passportInUse(const string& passport, int ownerId) {
    for (const auto& entry : users)
        if (entry.first != ownerId && openPassport(entry.second.passport) == passport) return true;
    return false;
}

// Asks until the passport is valid and unique. An empty answer is accepted only when optional.
string TamsApp::askPassport(bool optional, int ownerId) {
    while (true) {
        const string answer = toUpper(readLine(string("  Passport number") +
                                               (optional ? " (Enter to skip)" : "") + ": "));
        if (answer.empty() && optional) return "";
        if (!isValidPassport(answer)) {
            cout << "  A passport number has " << MIN_PASSPORT_LENGTH << " to " << MAX_PASSPORT_LENGTH
                 << " letters or digits.\n";
            continue;
        }
        if (passportInUse(answer, ownerId)) {
            cout << "  This passport number is already linked to another account.\n";
            continue;
        }
        return answer;
    }
}

string TamsApp::askNewPassword() {
    while (true) {
        const string p = readSecretRequired("  New password (min 8 characters, letters and digits): ");
        if (isStrongPassword(p)) return p;
        cout << "  The password must have at least 8 characters, including a letter and a digit.\n";
    }
}

// creates an account and returns its id. Customers self-register;
// administrators create staff accounts.
int TamsApp::createAccount(Role role) {
    string username;
    while (true) {
        username = readRequired("  Username: ");
        if (!usernameTaken(username)) break;
        cout << "  That username is already taken.\n";
    }
    const string password = askNewPassword();

    User u;
    u.id = nextId++;
    u.username = username;
    u.salt = newSalt();
    u.passwordHash = hashPassword(u.salt, password);
    u.fullName = readRequired("  Full name: ");
    u.phone = readLine("  Phone (optional): ");
    u.passport = sealPassport(askPassport(true, u.id));
    u.role = role;
    users[u.id] = u;
    cout << "  Account created. You can now log in as " << username << ".\n";
    return u.id;
}

// only the administrator creates staff accounts. A guide login is linked to a guide record.
void TamsApp::createStaffAccount() {
    if (!allowed(Permission::ManageStaff)) return;
    cout << "  1. Staff  2. Accountant  3. Local guide\n";
    const Role roles[] = {Role::Staff, Role::Accountant, Role::Guide};
    const Role role = roles[readInt("  Role: ", 1, 3) - 1];
    const int id = createAccount(role);

    if (role == Role::Guide && !guides.empty()) {
        vector<int> ids;
        cout << "  Link this login to a guide record:\n";
        for (const auto& entry : guides) {
            ids.push_back(entry.first);
            cout << "  " << ids.size() << ". " << entry.second.name << " (" << entry.second.languages << ")\n";
        }
        users[id].guideId = ids[readInt("  Choose guide: ", 1, int(ids.size())) - 1];
    }
    audit("ACCOUNT CREATED: " + users[id].username + " (" + ROLE_NAMES[int(role)] + ")");
}

// login with lockout after repeated failures. The same message is shown for an
// unknown username and a wrong password, so accounts cannot be guessed.
void TamsApp::login() {
    const string username = readRequired("  Username: ");
    const string password = readSecretRequired("  Password: ");
    User* u = findUserByName(username);
    if (!u) {
        cout << "  Invalid username or password.\n";
        return;
    }
    const time_t now = time(nullptr);
    if (u->lockedUntil > now) {
        cout << "  This account is locked after too many failed attempts. Try again in "
             << static_cast<long long>(u->lockedUntil - now) << " seconds.\n";
        return;
    }
    if (!sameText(hashPassword(u->salt, password), u->passwordHash)) {
        if (++u->failedLogins >= MAX_LOGIN_ATTEMPTS) {
            u->failedLogins = 0;
            u->lockedUntil = now + LOCKOUT_SECONDS;
            cout << "  Too many failed attempts. The account is locked for 5 minutes.\n";
        } else {
            cout << "  Invalid username or password.\n";
        }
        return;
    }
    u->failedLogins = 0;
    currentUserId = u->id;
    cout << "  Welcome, " << u->fullName << "!\n";
    audit("LOGIN");
    checkDocumentAlerts();
}

void TamsApp::logout() {
    audit("LOGOUT");
    currentUserId = 0;
    cout << "  You have been logged out.\n";
}

// ===========================================================================
// profile, passport number and travel history
// ===========================================================================

void TamsApp::profileMenu() {
    runMenu("My profile", {
        {"View profile and travel history", [this] { showProfile(); }},
        {"Update full name", [this] { updateName(); }},
        {"Update phone number", [this] { updatePhone(); }},
        {"Add or update passport number (needed for international services)", [this] { setPassport(); }},
        {"Remove passport number", [this] { removePassport(); }},
        {"Change password", [this] { changePassword(); }},
        {"Change display currency", [this] { chooseCurrency(); }},
    }, "Back");
}

void TamsApp::showProfile() {
    const User& u = me();
    cout << "  Username : " << u.username
         << "\n  Name     : " << u.fullName
         << "\n  Role     : " << ROLE_NAMES[int(u.role)]
         << "\n  Phone    : " << (u.phone.empty() ? "-" : u.phone)
         << "\n  Passport : " << maskStoredPassport(u.passport)
         << "\n  Currency : " << u.currency << '\n';
    printTravelHistory();
}

void TamsApp::printTravelHistory() {
    cout << "\n  Travel history:\n";
    bool any = false;
    for (const auto& entry : bookings) {
        const Booking& b = entry.second;
        if (b.userId != currentUserId) continue;
        any = true;
        cout << "    " << b.title << " (" << b.destination << "), departs " << formatDay(b.departure) << ", "
             << b.travellers << " traveller(s), " << BOOKING_STATUS_NAMES[int(b.status)] << '\n';
    }
    for (const auto& entry : registrations) {
        const Registration& r = entry.second;
        if (r.userId != currentUserId) continue;
        any = true;
        cout << "    " << CATEGORY_NAMES[int(r.category)] << ": " << r.programme << ", " << r.applicationStatus << '\n';
    }
    if (!any) cout << "    No travel history yet.\n";
}

void TamsApp::updateName() {
    const string name = readLine("  New full name (Enter to keep): ");
    if (!name.empty()) me().fullName = name;
    cout << "  Profile updated.\n";
}

void TamsApp::updatePhone() {
    const string phone = readLine("  New phone number (Enter to keep): ");
    if (!phone.empty()) me().phone = phone;
    cout << "  Profile updated.\n";
}

// Re-entering the password protects sensitive changes.
bool TamsApp::confirmPassword() {
    const string password = readSecretRequired("  Enter your current password to confirm: ");
    if (sameText(hashPassword(me().salt, password), me().passwordHash)) return true;
    cout << "  Password is incorrect.\n";
    return false;
}

// adds a passport number, or replaces the existing one.
void TamsApp::setPassport() {
    cout << "  Current passport: " << maskStoredPassport(me().passport) << '\n';
    if (!confirmPassword()) return;
    const string passport = askPassport(false, currentUserId);
    me().passport = sealPassport(passport);
    cout << "  Passport saved as " << maskPassport(passport)
         << ". International services are now available.\n";
}

// A passport cannot be removed while the customer has an active international registration.
void TamsApp::removePassport() {
    if (me().passport.empty()) {
        cout << "  No passport number is stored.\n";
        return;
    }
    for (const auto& entry : registrations) {
        const Registration& r = entry.second;
        if (r.userId == currentUserId && r.applicationStatus != "Cancelled" && r.applicationStatus != "Rejected") {
            cout << "  The passport is needed for your active registration #" << r.id << ". Cancel it first.\n";
            return;
        }
    }
    if (!confirmPassword()) return;
    if (!yesNo("  Remove the passport number from your profile?")) return;
    me().passport.clear();
    cout << "  Passport number removed.\n";
}

void TamsApp::changePassword() {
    if (!confirmPassword()) return;
    const string newPassword = askNewPassword();
    me().salt = newSalt();
    me().passwordHash = hashPassword(me().salt, newPassword);
    audit("PASSWORD CHANGED: " + me().username);
    cout << "  Password changed.\n";
}

void TamsApp::chooseCurrency() {
    vector<string> codes;
    for (const auto& entry : rates) codes.push_back(entry.first);
    for (size_t i = 0; i < codes.size(); ++i) cout << "  " << i + 1 << ". " << codes[i] << '\n';
    me().currency = codes[readInt("  Select currency: ", 1, int(codes.size())) - 1];
    cout << "  Amounts will be shown in " << me().currency << ".\n";
}

// in-app notifications. Email and SMS delivery is represented by these records.
void TamsApp::showNotices() {
    bool any = false;
    for (const auto& n : notices)
        if (n.userId == currentUserId) {
            any = true;
            cout << "  - " << n.text << '\n';
        }
    if (!any) cout << "  No notifications.\n";
}

}  // namespace tams
