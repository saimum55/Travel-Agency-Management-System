// Admin.cpp - administration, the audit log
// and management reports.
#include "TamsApp.h"

#include <algorithm>
#include <fstream>
#include <iostream>
#include <map>
#include <utility>
#include <vector>

using namespace std;

namespace tams {

// every critical action is written with the user and a timestamp.
void TamsApp::audit(const string& action) {
    const string who = currentUserId != 0 ? me().username : "system";
    auditEntries.push_back(timestamp() + " | " + who + " | " + action);
}

void TamsApp::showAuditLog() {
    if (!allowed(Permission::ViewAudit)) return;
    if (auditEntries.empty()) {
        cout << "  No audit entries yet.\n";
        return;
    }
    for (const string& line : auditEntries) cout << "  " << line << '\n';
    pressEnterToGoBack();
}

void TamsApp::adminCatalogueMenu() {
    runMenu("Destinations and budget packages", {
        {"Add destination", [this] { addDestination(); }},
        {"Update destination description", [this] { updateDestination(); }},
        {"Activate or deactivate destination", [this] { toggleDestination(); }},
        {"Add budget package", [this] { addBudgetPackage(); }},
        {"Update package prices", [this] { updatePackagePrices(); }},
        {"Activate or deactivate package", [this] { togglePackage(); }},
    }, "Back");
}

void TamsApp::adminFinanceMenu() {
    runMenu("Promo codes and exchange rates", {
        {"Create promo code", [this] { createPromo(); }},
        {"Update exchange rate", [this] { updateExchangeRate(); }},
    }, "Back");
}

// ===========================================================================
// Destinations
// ===========================================================================

void TamsApp::addDestination() {
    if (!allowed(Permission::ManageCatalogue)) return;
    Destination d;
    d.name = readRequired("  Name: ");
    d.description = readRequired("  Description: ");
    d.seasons = readRequired("  Best seasons: ");
    store(destinations, d);
    audit("DESTINATION ADDED: " + d.name);
    cout << "  Destination added.\n";
}

void TamsApp::updateDestination() {
    if (!allowed(Permission::ManageCatalogue)) return;
    Destination* d = lookup(destinations, pickDestination(true));
    const string description = readLine("  New description (Enter to keep): ");
    const string seasons = readLine("  New best seasons (Enter to keep): ");
    if (!description.empty()) d->description = description;
    if (!seasons.empty()) d->seasons = seasons;
    audit("DESTINATION UPDATED: " + d->name);
    cout << "  Destination updated.\n";
}

void TamsApp::toggleDestination() {
    if (!allowed(Permission::ManageCatalogue)) return;
    Destination* d = lookup(destinations, pickDestination(true));
    d->active = !d->active;
    audit("DESTINATION " + d->name + (d->active ? " ACTIVATED" : " DEACTIVATED"));
    cout << "  " << d->name << " is now " << (d->active ? "active" : "inactive") << ".\n";
}

// ===========================================================================
// Budget packages
// ===========================================================================

void TamsApp::addBudgetPackage() {
    if (!allowed(Permission::ManageCatalogue)) return;
    BudgetPackage pk;
    pk.destId = pickDestination(true);
    cout << "  1. Economy  2. Standard  3. Premium\n";
    pk.tier = readInt("  Tier: ", 1, 3) - 1;
    pk.name = readRequired("  Package name: ");
    pk.guidePerDay = readAmount("  Local guide per day (BDT): ", 0);
    pk.mealsPerDay = readAmount("  Meals per person per day (BDT): ", 0);
    pk.otherPerPerson = readAmount("  Other charges per person (BDT): ", 0);
    store(budgetPackages, pk);
    audit("PACKAGE ADDED: " + pk.name);
    cout << "  Package added.\n";
}

// Price changes are audited. Existing bookings keep the price agreed when they were booked.
void TamsApp::updatePackagePrices() {
    if (!allowed(Permission::ManageCatalogue)) return;
    BudgetPackage* pk = lookup(budgetPackages, pickPackage(pickDestination(true), false));
    pk->guidePerDay = readAmount("  Local guide per day (BDT): ", 0);
    pk->mealsPerDay = readAmount("  Meals per person per day (BDT): ", 0);
    pk->otherPerPerson = readAmount("  Other charges per person (BDT): ", 0);
    audit("PRICE CHANGE: package " + pk->name);
    cout << "  Prices updated. Existing bookings keep the price agreed when booked.\n";
}

void TamsApp::togglePackage() {
    if (!allowed(Permission::ManageCatalogue)) return;
    BudgetPackage* pk = lookup(budgetPackages, pickPackage(pickDestination(true), false));
    pk->active = !pk->active;
    audit("PACKAGE " + pk->name + (pk->active ? " ACTIVATED" : " DEACTIVATED"));
    cout << "  Package is now " << (pk->active ? "active" : "inactive") << ".\n";
}

// ===========================================================================
// Promo codes and exchange rates
// ===========================================================================

void TamsApp::createPromo() {
    if (!allowed(Permission::ManagePromos)) return;
    const string code = toUpper(readRequired("  Promo code: "));
    if (promos.count(code)) {
        cout << "  That code already exists.\n";
        return;
    }
    const int percent = readInt("  Discount percent (1-50): ", 1, 50);
    const Day expiry = readFutureDate("  Expiry date");
    promos[code] = Promo{code, percent, expiry};
    audit("PROMO CREATED: " + code);
    cout << "  Promo code " << code << " created.\n";
}

void TamsApp::updateExchangeRate() {
    if (!allowed(Permission::ManageRates)) return;
    vector<string> editable;
    for (const auto& entry : rates)
        if (entry.first != "BDT") editable.push_back(entry.first);
    for (size_t i = 0; i < editable.size(); ++i)
        cout << "  " << i + 1 << ". " << editable[i] << " (" << rates.at(editable[i]) << " per BDT)\n";
    const string code = editable[readInt("  Select currency: ", 1, int(editable.size())) - 1];
    rates.at(code) = readAmount("  New rate (units per 1 BDT): ", 0.0001);
    audit("EXCHANGE RATE " + code + " set to " + formatAmount(rates.at(code)));
    cout << "  Rate updated. Amounts are now shown with the new rate.\n";
}

// ===========================================================================
// Reports: bookings, revenue, popular destinations, supplier usage,
// guide performance, outstanding payments and customer ratings.
// ===========================================================================

void TamsApp::showReports() {
    if (!allowed(Permission::ViewReports)) return;

    int byStatus[3] = {0, 0, 0};
    double collected = 0, refunded = 0, outstanding = 0;
    map<string, int> popular;                // bookings per destination
    for (const auto& entry : bookings) {
        const Booking& b = entry.second;
        byStatus[int(b.status)]++;
        collected += netPaid(b) + refundedSoFar(b);
        refunded += refundedSoFar(b);
        if (b.status != BookingStatus::Cancelled) {
            outstanding += balanceOf(b);
            popular[b.destination]++;
        }
    }

    cout << "\n  BOOKINGS AND REVENUE\n"
         << "    Bookings          : " << bookings.size() << " (pending " << byStatus[0] << ", confirmed "
         << byStatus[1] << ", cancelled " << byStatus[2] << ")\n"
         << "    Payments received : " << money(collected) << '\n'
         << "    Refunds paid      : " << money(refunded) << '\n'
         << "    Outstanding       : " << money(outstanding) << '\n';

    vector<pair<string, int>> ranking(popular.begin(), popular.end());
    sort(ranking.begin(), ranking.end(), [](const auto& a, const auto& b) { return a.second > b.second; });
    cout << "\n  POPULAR DESTINATIONS (active bookings)\n";
    if (ranking.empty()) cout << "    No bookings yet.\n";
    for (const auto& r : ranking) cout << "    " << padRight(r.first, 30) << r.second << " booking(s)\n";

    cout << "\n  SUPPLIER USAGE (reservations)\n";
    bool anyUsage = false;
    for (const auto& e : transports) {
        if (e.second.slots.empty()) continue;
        anyUsage = true;
        cout << "    " << padRight("Transport: " + e.second.name, 50) << e.second.slots.size() << '\n';
    }
    for (const auto& e : hotels) {
        if (e.second.slots.empty()) continue;
        anyUsage = true;
        cout << "    " << padRight("Hotel: " + e.second.name, 50) << e.second.slots.size() << '\n';
    }
    if (!anyUsage) cout << "    No reservations yet.\n";

    cout << "\n  GUIDE PERFORMANCE\n";
    if (guides.empty()) cout << "    No guides on record.\n";
    for (const auto& e : guides) {
        int assignments = 0, days = 0;
        for (const Slot& s : e.second.slots) {
            if (s.bookingId == 0) continue;          // skip manual leave blocks
            ++assignments;
            days += int(s.to - s.from + 1);
        }
        cout << "    " << padRight(e.second.name, 24) << assignments << " assignment(s), " << days << " day(s)\n";
    }

    cout << "\n  CUSTOMER RATINGS\n";
    if (feedbacks.empty()) {
        cout << "    No ratings yet.\n";
    } else {
        int total = 0;
        for (const auto& e : feedbacks) total += e.second.rating;
        cout << "    " << feedbacks.size() << " rating(s), average "
             << formatAmount(double(total) / double(feedbacks.size())) << " out of 5\n";
    }
}

}  // namespace tams
