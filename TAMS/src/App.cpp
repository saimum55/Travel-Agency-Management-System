// App.cpp - application shell: the main loop, menus for each role, permission
// checks and money display in the customer's chosen currency.
#include "TamsApp.h"

#include <cmath>
#include <ctime>
#include <iostream>
#include <sstream>
#include <iomanip>

using namespace std;

namespace tams {

TamsApp::TamsApp() { seed(); }

void TamsApp::run() {
    while (true) {
        if (currentUserId == 0) {
            if (runMenu("Welcome to TAMS", guestItems(), "Exit")) break;
        } else {
            const string title = ROLE_NAMES[int(me().role)] + " dashboard - " + me().fullName;
            if (runMenu(title, roleItems(), "Log out")) logout();
        }
    }
    cout << "\nThank you for using TAMS.\n";
}

// Shows a numbered menu and runs the chosen action. A GoBack thrown by a form
// returns the user to this menu. Returns true when the exit option is chosen, and
// false when the login state changed (log in or log out).
bool TamsApp::runMenu(const string& title, const vector<MenuItem>& items, const string& exitLabel) {
    const int sessionAtStart = currentUserId;
    while (true) {
        cout << "\n========== " << title << " ==========\n"
             << "  Live: " << timestamp() << '\n'
             << "  " << liveRatesText() << '\n';
        for (size_t i = 0; i < items.size(); ++i)
            cout << padLeft(to_string(i + 1), 3) << ". " << items[i].label << '\n';
        cout << "  0. " << exitLabel << '\n';

        const int choice = readInt("Select option: ", 0, int(items.size()));
        if (choice == 0) return true;
        try {
            items[choice - 1].action();
        } catch (const GoBack&) {
            cout << "  Back to the menu.\n";
        }
        if (currentUserId != sessionAtStart) return false;
    }
}

// ===========================================================================
// Menus for each role
// ===========================================================================

vector<MenuItem> TamsApp::guestItems() {
    return {
        {"Log in", [this] { login(); }},
        {"Create a customer account", [this] { createAccount(Role::Customer); }},
    };
}

vector<MenuItem> TamsApp::roleItems() {
    switch (me().role) {
        case Role::Customer:   return customerItems();
        case Role::Staff:      return staffItems();
        case Role::Admin:      return adminItems();
        case Role::Accountant: return accountantItems();
        case Role::Guide:      return guideItems();
    }
    return {};
}

vector<MenuItem> TamsApp::customerItems() {
    return {
        {"Browse destinations", [this] { browseDestinations(); pressEnterToGoBack(); }},
        {"See hotels and transport", [this] { showOptions(); pressEnterToGoBack(); }},
        {"Create a custom tour plan", [this] { createPlan(); }},
        {"Customise a tour plan", [this] { customisePlan(); }},
        {"Book a fixed-departure tour", [this] { bookTour(false); }},
        {"My bookings: pay, change date, cancel, invoice", [this] { myBookings(); }},
        {"Rate a completed tour", [this] { leaveFeedback(); }},
        {"International services", [this] { internationalMenu(); }},
        {"My profile, passport and travel history", [this] { profileMenu(); }},
        {"Notifications", [this] { showNotices(); }},
        {"AI-Driven Smart Tour Plan", [this] { generateAiTourPlan(); }},
        {"AI travel assistant: chat (type done to finish, good to save an answer)", [this] { askAiAssistant(); }},
    };
}

vector<MenuItem> TamsApp::staffItems() {
    return {
        {"View all bookings", [this] { listBookings(); pressEnterToGoBack(); }},
        {"Create a tour plan for a customer", [this] { createPlan(); }},
        {"Customise an open tour plan", [this] { customisePlan(); }},
        {"Check availability", [this] { checkAvailability(); }},
        {"Detect scheduling conflicts", [this] { detectConflicts(); }},
        {"Manage transport, hotels and guides", [this] { manageLogistics(); }},
        {"Process registrations: documents, visa and status", [this] { processRegistrations(); }},
        {"My profile", [this] { profileMenu(); }},
    };
}

vector<MenuItem> TamsApp::accountantItems() {
    return {
        {"Record an offline payment", [this] { recordOfflinePayment(); }},
        {"Process refunds", [this] { processRefunds(); }},
        {"Generate an invoice", [this] { invoiceForBooking(); }},
        {"View all bookings", [this] { listBookings(); pressEnterToGoBack(); }},
        {"Reports", [this] { showReports(); pressEnterToGoBack(); }},
        {"My profile", [this] { profileMenu(); }},
    };
}

vector<MenuItem> TamsApp::guideItems() {
    return {
        {"My assignments", [this] { viewAssignments(); pressEnterToGoBack(); }},
        {"Notifications", [this] { showNotices(); }},
        {"My profile", [this] { profileMenu(); }},
    };
}

vector<MenuItem> TamsApp::adminItems() {
    return {
        {"Destinations and budget packages", [this] { adminCatalogueMenu(); }},
        {"International catalogue: tours, programmes, Hajj/Umrah", [this] { adminInternationalMenu(); }},
        {"Promo codes and exchange rates", [this] { adminFinanceMenu(); }},
        {"Create staff, accountant or guide account", [this] { createStaffAccount(); }},
        {"View all bookings", [this] { listBookings(); }},
        {"Reports: bookings, revenue, usage and ratings", [this] { showReports(); pressEnterToGoBack(); }},
        {"Audit log", [this] { showAuditLog(); }},
        {"My profile", [this] { profileMenu(); }},
    };
}

// ===========================================================================
// Helpers: current user, permissions, notifications and money display
// ===========================================================================

User& TamsApp::me() { return users.at(currentUserId); }

// checks the logged-in user's role before a protected action runs.
bool TamsApp::allowed(Permission p) {
    if (currentUserId != 0 && hasPermission(me().role, p)) return true;
    cout << "  Your account does not have access to this feature.\n";
    return false;
}

bool TamsApp::hasPermission(Role role, Permission p) {
    switch (role) {
        case Role::Customer:
            return p == Permission::BookTour || p == Permission::ManageOwnBookings ||
                   p == Permission::ApplyInternational || p == Permission::PlanTours;
        case Role::Staff:
            return p == Permission::PlanTours || p == Permission::ManageLogistics ||
                   p == Permission::ViewAllBookings || p == Permission::ProcessRegistrations;
        case Role::Admin:
            return p == Permission::ViewAllBookings || p == Permission::ManageCatalogue ||
                   p == Permission::ManageTours || p == Permission::ManageProgrammes ||
                   p == Permission::ManagePilgrimPackages || p == Permission::ManagePromos ||
                   p == Permission::ManageRates || p == Permission::ManageStaff ||
                   p == Permission::ViewReports || p == Permission::ViewAudit;
        case Role::Accountant:
            return p == Permission::ViewAllBookings || p == Permission::RecordPayments ||
                   p == Permission::ProcessRefunds || p == Permission::GenerateInvoices ||
                   p == Permission::ViewReports;
        case Role::Guide:
            return p == Permission::ViewAssignments;
    }
    return false;
}

void TamsApp::notify(int userId, const string& text) { notices.push_back({userId, text}); }

string TamsApp::fullNameOf(int userId) {
    const auto it = users.find(userId);
    return it == users.end() ? "-" : it->second.fullName;
}

string TamsApp::destinationName(int id) {
    const Destination* d = lookup(destinations, id);
    return d ? d->name : "Unknown";
}

string TamsApp::activeCurrency() { return currentUserId != 0 ? me().currency : "BDT"; }

// converts a BDT amount into another currency using the current exchange rate.
// Live exchange rate: the administrator's rate with a small intraday movement
// (about +/-0.6%) driven by the system clock. A production system would read a rate feed here.
double TamsApp::liveRate(const string& code) {
    if (code == "BDT") return 1.0;
    const double phase = double(code.size());
    const double wobble = sin(double(time(nullptr)) / 1800.0 + phase) * 0.006;
    return rates.at(code) * (1.0 + wobble);
}

// Live rates shown as BDT per unit of foreign currency, e.g. "USD = BDT 110.23".
string TamsApp::liveRatesText() {
    ostringstream out;
    out << fixed << setprecision(2);
    for (const string code : {"USD", "EUR", "GBP", "SAR"})
        out << code << " = BDT " << 1.0 / liveRate(code) << "   ";
    return out.str();
}

string TamsApp::moneyIn(double bdt, const string& code) {
    ostringstream out;
    out << code << ' ' << fixed << setprecision(2) << bdt * liveRate(code);
    return out.str();
}

string TamsApp::money(double bdt) { return moneyIn(bdt, activeCurrency()); }

string TamsApp::moneyFor(int userId, double bdt) { return moneyIn(bdt, users.at(userId).currency); }

// Shows BDT and, when different, the customer's own currency, e.g. "BDT 19800.00 (USD 180.00)".
string TamsApp::dual(double bdt, int userId) {
    if (users.at(userId).currency == "BDT") return moneyIn(bdt, "BDT");
    return moneyIn(bdt, "BDT") + " (" + moneyFor(userId, bdt) + ")";
}

}  // namespace tams
