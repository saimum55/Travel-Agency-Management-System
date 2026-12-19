// Planning.cpp - tour planning and costing, logistics and
// availability and the local guide's assignment view.
#include "TamsApp.h"
#include "AiAssistant.h"
#include <algorithm>
#include <cstring>
#include <fstream>
#include <iostream>
#include <initializer_list>
#include <set>
#include <sstream>

using namespace std;

namespace tams {

// ===========================================================================
// Costing. Every screen, booking and itinerary uses this one function.
// ===========================================================================

Cost TamsApp::calculateCost(const Plan& p) {
    Cost c;
    const int rooms = (p.travellers + 1) / 2;   // two travellers share one room
    const int nights = p.days - 1;
    const Transport* t = lookup(transports, p.transportId);
    const Hotel* h = lookup(hotels, p.hotelId);
    const BudgetPackage* pk = lookup(budgetPackages, p.packageId);

    // Services follow the demand for the travel date; the pick-up fee is fixed.
    const double demand = demandFor(p.start).combined();
    if (p.useTransport && t) c.transport = t->pricePerPerson * p.travellers * demand;
    if (p.useHotel && h) c.hotel = h->ratePerNight * rooms * nights * demand;
    if (pk && p.useGuide) c.guide = pk->guidePerDay * p.days * demand;
    if (pk && p.useMeals) c.meals = pk->mealsPerDay * p.travellers * p.days * demand;
    if (pk) c.other = pk->otherPerPerson * p.travellers * demand;
    if (p.usePickup) c.pickup = PICKUP_FEE;

    const double services = c.transport + c.hotel + c.guide + c.meals + c.other;
    c.discount = round2(services * groupDiscountRate(p.travellers));
    return c;
}

void TamsApp::printCost(const Plan& p) {
    const Cost c = calculateCost(p);
    cout << "    Transport        " << money(c.transport) << '\n'
         << "    Hotel            " << money(c.hotel) << '\n'
         << "    Local guide      " << money(c.guide) << '\n'
         << "    Meals            " << money(c.meals) << '\n'
         << "    Other charges    " << money(c.other) << '\n'
         << "    Airport pickup   " << money(c.pickup) << '\n';
    if (c.discount > 0) cout << "    Group discount  -" << money(c.discount) << '\n';
    cout << "    ------------------------------------\n"
         << "    FULL TOUR TOTAL  " << money(c.total()) << '\n'
         << "    Per person       " << money(c.total() / p.travellers) << '\n'
         << "    Price basis      " << demandText(demandFor(p.start)) << " for "
         << formatDay(p.start) << '\n';
}

// Id of the cheapest transport or hotel of a destination (0 if there is none).
int TamsApp::cheapestTransport(int destId) {
    int best = 0;
    for (const auto& entry : transports) {
        const Transport& t = entry.second;
        if (t.destId != destId) continue;
        if (best == 0 || t.pricePerPerson < transports.at(best).pricePerPerson) best = t.id;
    }
    return best;
}

int TamsApp::cheapestHotel(int destId) {
    int best = 0;
    for (const auto& entry : hotels) {
        const Hotel& h = entry.second;
        if (h.destId != destId) continue;
        if (best == 0 || h.ratePerNight < hotels.at(best).ratePerNight) best = h.id;
    }
    return best;
}

// The active budget package of a destination for one tier (0 if none).
int TamsApp::packageFor(int destId, int tier) {
    for (const auto& entry : budgetPackages) {
        const BudgetPackage& pk = entry.second;
        if (pk.destId == destId && pk.tier == tier && pk.active) return pk.id;
    }
    return 0;
}

// ===========================================================================
// Choosing from lists. Each function shows a numbered list and returns the chosen id.
// Typing 0 throws GoBack, which returns the user to the menu.
// ===========================================================================

int TamsApp::pickDestination(bool includeInactive) {
    vector<int> ids;
    for (const auto& entry : destinations) {
        const Destination& d = entry.second;
        if (!includeInactive && !d.active) continue;
        ids.push_back(d.id);
        cout << "  " << ids.size() << ". " << d.name << (d.active ? "" : " [inactive]") << '\n';
    }
    if (ids.empty()) {
        cout << "  No destinations are available.\n";
        throw GoBack();
    }
    return ids[readChoice("  Choose destination", 1, int(ids.size())) - 1];
}

// Budget packages of one destination. activeOnly hides deactivated packages.
int TamsApp::pickPackage(int destId, bool activeOnly) {
    vector<int> ids;
    for (const auto& entry : budgetPackages) {
        const BudgetPackage& pk = entry.second;
        if (pk.destId != destId || (activeOnly && !pk.active)) continue;
        ids.push_back(pk.id);
        cout << "  " << ids.size() << ". " << pk.name << " (" << TIER_NAMES[pk.tier] << ") - guide "
             << money(pk.guidePerDay) << "/day, meals " << money(pk.mealsPerDay) << "/person/day, other "
             << money(pk.otherPerPerson) << "/person" << (pk.active ? "" : " [inactive]") << '\n';
    }
    if (ids.empty()) {
        cout << "  No budget packages exist for this destination.\n";
        throw GoBack();
    }
    return ids[readChoice("  Choose budget package", 1, int(ids.size())) - 1];
}

// Transport list. Each option shows its price per person, the transport total and the full tour total.
// If no hotel is chosen yet, the full tour is priced with the cheapest hotel.
int TamsApp::pickTransport(const Plan& p) {
    while (true) {
        cout << "  Prices for " << p.travellers << " traveller(s), " << p.days << " days";
        if (p.hotelId == 0) cout << " (FULL TOUR uses the cheapest hotel for now)";
        cout << '\n';

        vector<int> ids;
        string lastType;
        for (const auto& entry : transports) {
            const Transport& t = entry.second;
            if (t.destId != p.destId) continue;
            if (t.type != lastType) {
                cout << "  --- " << t.type << " ---\n";
                lastType = t.type;
            }
            Plan test = p;                              // price this option on a copy of the plan
            test.transportId = t.id;
            if (test.hotelId == 0) test.hotelId = cheapestHotel(p.destId);
            const Cost c = calculateCost(test);

            ids.push_back(t.id);
            cout << "  " << padRight(to_string(ids.size()) + ".", 4) << padRight(t.category, 18)
                 << padRight(t.name, 34) << padRight(money(t.pricePerPerson) + "/person", 26)
                 << "Transport: " << padRight(money(c.transport), 22) << "FULL TOUR: " << money(c.total()) << '\n';
        }
        const int addOption = int(ids.size()) + 1;
        cout << "  " << addOption << ". Add a new transport\n";
        const int choice = readChoice("  Choose transport", 1, addOption);
        if (choice < addOption) return ids[choice - 1];
        addNewTransport(p.destId);                      // then the list is shown again
    }
}

// Hotel list. Each option shows its rate per night, the hotel total and the full tour total.
int TamsApp::pickHotel(const Plan& p) {
    while (true) {
        cout << "  " << (p.travellers + 1) / 2 << " room(s) x " << p.days - 1 << " night(s)";
        if (p.transportId == 0) cout << " (FULL TOUR uses the cheapest transport for now)";
        cout << '\n';

        vector<int> ids;
        for (const auto& entry : hotels) {
            const Hotel& h = entry.second;
            if (h.destId != p.destId) continue;
            Plan test = p;                              // price this hotel on a copy of the plan
            test.hotelId = h.id;
            if (test.transportId == 0) test.transportId = cheapestTransport(p.destId);
            const Cost c = calculateCost(test);

            ids.push_back(h.id);
            cout << "  " << padRight(to_string(ids.size()) + ".", 4) << padRight(h.category, 9)
                 << padRight(h.name, 30) << padRight(money(h.ratePerNight) + "/night", 26)
                 << "Hotel: " << padRight(money(c.hotel), 22) << "FULL TOUR: " << money(c.total()) << '\n';
        }
        const int addOption = int(ids.size()) + 1;
        cout << "  " << addOption << ". Add a new hotel\n";
        const int choice = readChoice("  Choose hotel", 1, addOption);
        if (choice < addOption) return ids[choice - 1];
        addNewHotel(p.destId);
    }
}

// Guide list for the plan's dates. A guide can also be added or blocked here.
int TamsApp::pickGuide(const Plan& p) {
    const Day from = p.start, to = p.start + p.days - 1;
    while (true) {
        vector<int> ids;
        for (const auto& entry : guides) {
            const Guide& g = entry.second;
            if (g.destId != p.destId) continue;
            ids.push_back(g.id);
            cout << "  " << padRight(to_string(ids.size()) + ".", 4) << padRight(g.name, 20)
                 << padRight(g.languages, 26)
                 << (freeUnits(g.slots, 1, from, to) > 0 ? "available" : "not available") << '\n';
        }
        const int addOption = int(ids.size()) + 1;
        const int blockOption = addOption + 1;
        cout << "  " << addOption << ". Add a new guide\n"
             << "  " << blockOption << ". Block a guide's dates\n";

        const int choice = readChoice("  Choose guide", 1, blockOption);
        if (choice < addOption) {
            if (freeUnits(guides.at(ids[choice - 1]).slots, 1, from, to) > 0) return ids[choice - 1];
            cout << "  This guide is not available on these dates. Choose another.\n";
        } else if (choice == addOption) {
            addNewGuide(p.destId);
        } else {
            blockGuideDates(p.destId);
        }
    }
}

// Asks which customer a staff-created plan belongs to.
int TamsApp::askCustomerOwner() {
    while (true) {
        const string name = readRequired("  Customer username (0 = back): ");
        if (name == "0") throw GoBack();
        User* u = findUserByName(name);
        if (u && u->role == Role::Customer) return u->id;
        cout << "  No customer account with that username.\n";
    }
}

// ===========================================================================
// Adding options while planning
// ===========================================================================

void TamsApp::addNewTransport(int destId) {
    cout << "  1. Bus  2. Train  3. Plane  4. Jeep  5. Ship\n";
    Transport t;
    t.destId = destId;
    t.type = TRANSPORT_TYPES[readChoice("  Type", 1, 5) - 1];
    t.category = readRequired("  Category (AC, Non-AC, Sleeper, Economy, Business ...): ");
    t.name = readRequired("  Name: ");
    t.capacity = readInt("  Seats (1-1000): ", 1, 1000);
    t.pricePerPerson = readAmount("  Price per person (BDT): ", 0);
    store(transports, t);
    cout << "  Transport added.\n";
}

void TamsApp::addNewHotel(int destId) {
    cout << "  1. Budget  2. 3-Star  3. 4-Star  4. 5-Star  5. Resort\n";
    Hotel h;
    h.destId = destId;
    h.category = HOTEL_CATEGORIES[readChoice("  Category", 1, 5) - 1];
    h.name = readRequired("  Name: ");
    h.rooms = readInt("  Number of rooms (1-1000): ", 1, 1000);
    h.ratePerNight = readAmount("  Rate per room per night (BDT): ", 0);
    store(hotels, h);
    cout << "  Hotel added.\n";
}

void TamsApp::addNewGuide(int destId) {
    Guide g;
    g.destId = destId;
    g.name = readRequired("  Name: ");
    g.languages = readRequired("  Languages: ");
    store(guides, g);
    cout << "  Guide added.\n";
}

// Marks a guide as unavailable for a period, for example on leave.
void TamsApp::blockGuideDates(int destId) {
    vector<int> ids;
    for (const auto& entry : guides)
        if (entry.second.destId == destId) ids.push_back(entry.first);
    if (ids.empty()) {
        cout << "  There are no guides here.\n";
        return;
    }
    for (size_t i = 0; i < ids.size(); ++i)
        cout << "  " << i + 1 << ". " << guides.at(ids[i]).name << '\n';
    Guide& g = guides.at(ids[readChoice("  Choose guide", 1, int(ids.size())) - 1]);

    const Day from = readFutureDate("  From date");
    const Day to = from + readInt("  Number of days (1-60): ", 1, 60) - 1;
    g.slots.push_back({from, to, 1, 0});
    cout << "  " << g.name << " is blocked from " << formatDay(from) << " to " << formatDay(to) << ".\n";
}

// Logistics menu for staff. Each action asks for a destination first.
void TamsApp::manageLogistics() {
    if (!allowed(Permission::ManageLogistics)) return;
    runMenu("Transport, hotels and guides", {
        {"Add transport option", [this] { addNewTransport(pickDestination()); }},
        {"Add hotel", [this] { addNewHotel(pickDestination()); }},
        {"Add local guide", [this] { addNewGuide(pickDestination()); }},
        {"Block a guide's dates (leave)", [this] { blockGuideDates(pickDestination()); }},
    }, "Back");
}

// ===========================================================================
// Menu 1: browse destinations
// ===========================================================================

void TamsApp::browseDestinations() {
    for (const auto& entry : destinations) {
        const Destination& d = entry.second;
        if (!d.active) continue;
        cout << "\n  " << d.name << '\n'
             << "    " << d.description << '\n'
             << "    Best seasons: " << d.seasons << '\n'
             << "    Estimate per person (3 days, 2 sharing a room, cheapest transport and hotel, meals):\n";

        Plan sample;
        sample.destId = d.id;
        sample.travellers = 2;
        sample.days = 3;
        sample.start = today() + 14;          // estimate for a departure two weeks ahead
        sample.transportId = cheapestTransport(d.id);
        sample.hotelId = cheapestHotel(d.id);
        for (int tier = 0; tier < 3; ++tier) {
            sample.packageId = packageFor(d.id, tier);
            if (sample.packageId == 0) continue;     // no active package for this tier
            cout << "      " << padRight(TIER_NAMES[tier], 10) << money(calculateCost(sample).total() / 2) << '\n';
        }
    }
    cout << "\n  Tip: 'See hotels and transport' shows every option with prices.\n";
}

// ===========================================================================
// Menu 2: hotels, transport and budget packages of one destination
// ===========================================================================

void TamsApp::showOptions() {
    const int destId = pickDestination();

    cout << "\n  Hotels in " << destinationName(destId) << ":\n";
    for (const auto& entry : hotels) {
        const Hotel& h = entry.second;
        if (h.destId == destId)
            cout << "    " << padRight(h.category, 9) << padRight(h.name, 30) << money(h.ratePerNight)
                 << " per room per night (" << h.rooms << " rooms)\n";
    }

    cout << "\n  Transport to " << destinationName(destId) << ":\n";
    string lastType;
    for (const auto& entry : transports) {
        const Transport& t = entry.second;
        if (t.destId != destId) continue;
        if (t.type != lastType) {
            cout << "    --- " << t.type << " ---\n";
            lastType = t.type;
        }
        cout << "    " << padRight(t.category, 18) << padRight(t.name, 34) << money(t.pricePerPerson)
             << " per person (" << t.capacity << " seats)\n";
    }

    cout << "\n  Budget packages (added to every plan):\n";
    for (const auto& entry : budgetPackages) {
        const BudgetPackage& pk = entry.second;
        if (pk.destId != destId || !pk.active) continue;
        cout << "    " << padRight(TIER_NAMES[pk.tier], 10) << "guide " << money(pk.guidePerDay) << "/day, meals "
             << money(pk.mealsPerDay) << "/person/day, other " << money(pk.otherPerPerson) << "/person\n";
    }
}

// ===========================================================================
// Menu 3: create a tour plan
// ===========================================================================

void TamsApp::createPlan() {
    if (!allowed(Permission::PlanTours)) return;
    Plan p;
    p.userId = (me().role == Role::Staff) ? askCustomerOwner() : currentUserId;

    p.destId = pickDestination();

    // Tour type and number of travellers
    cout << "  1. Single  2. Family  3. Group\n";
    p.tourType = readChoice("  Tour type", 1, 3) - 1;
    if (p.tourType == 0) p.travellers = 1;
    else if (p.tourType == 1) p.travellers = readChoice("  Number of travellers (2-10)", 2, 10);
    else p.travellers = readChoice("  Group size (5-200)", 5, 200);
    if (p.tourType != 0) p.members = readRequired("  Traveller names (comma separated): ");

    p.start = readFutureDate("  Start date");
    p.days = readChoice("  Duration in days (2-30)", 2, 30);

    // Budget package
    p.packageId = pickPackage(p.destId, true);

    // Extra services are asked first, so the prices in the lists are full tour prices.
    p.useGuide = yesNo("  Include a local guide?");
    p.useMeals = yesNo("  Include meals?");
    p.usePickup = yesNo("  Include airport pickup?");

    cout << "\n  Choose your transport:\n";
    p.transportId = pickTransport(p);
    cout << "\n  Choose your hotel:\n";
    p.hotelId = pickHotel(p);
    if (p.useGuide) {
        cout << "\n  Choose your local guide:\n";
        p.guideId = pickGuide(p);
    }

    const int id = store(plans, p);
    Plan& saved = plans.at(id);
    cout << "\n  Tour plan #" << saved.id << " saved. Cost:\n";
    printCost(saved);
    confirmTour(saved);
}

// Final step of creating or customising a plan: confirm, then book.
void TamsApp::confirmTour(Plan& p) {
    if (!yesNo("\n  Confirm this tour and book it now?")) {
        cout << "  Not booked yet. You can confirm it later from 'Customise a tour plan'.\n";
        return;
    }
    bookPlan(p);
}

// ===========================================================================
// Menu 4: customise an open plan
// ===========================================================================

Plan* TamsApp::pickOpenPlan() {
    vector<Plan*> open;
    for (auto& entry : plans) {
        Plan& p = entry.second;
        if (p.booked || p.cancelled) continue;
        if (me().role == Role::Customer && p.userId != currentUserId) continue;   // customers see their own plans
        open.push_back(&p);
    }
    if (open.empty()) {
        cout << "  No open tour plans. Create one first.\n";
        return nullptr;
    }
    for (size_t i = 0; i < open.size(); ++i)
        cout << "  " << i + 1 << ". Plan #" << open[i]->id << " - " << destinationName(open[i]->destId) << ", "
             << formatDay(open[i]->start) << ", " << open[i]->days << " days, "
             << open[i]->travellers << " traveller(s)\n";
    return open[readChoice("  Choose plan", 1, int(open.size())) - 1];
}

void TamsApp::customisePlan() {
    if (!allowed(Permission::PlanTours)) return;
    Plan* p = pickOpenPlan();
    if (!p) return;

    auto onOff = [](bool value) { return value ? "ON " : "OFF"; };
    while (true) {
        cout << "\n  1. Transport [" << onOff(p->useTransport) << "]    2. Hotel [" << onOff(p->useHotel) << "]\n"
             << "  3. Guide     [" << onOff(p->useGuide) << "]    4. Meals [" << onOff(p->useMeals) << "]\n"
             << "  5. Airport pickup [" << onOff(p->usePickup) << "]\n"
             << "  6. Change transport option    7. Change hotel option\n"
             << "  8. Change guide\n"
             << "  0. Finish\n";
        const int choice = readInt("  Choose: ", 0, 8);
        if (choice == 0) break;

        if (choice == 1) p->useTransport = !p->useTransport;
        else if (choice == 2) p->useHotel = !p->useHotel;
        else if (choice == 3) {
            p->useGuide = !p->useGuide;
            if (p->useGuide && p->guideId == 0) p->guideId = pickGuide(*p);
        }
        else if (choice == 4) p->useMeals = !p->useMeals;
        else if (choice == 5) p->usePickup = !p->usePickup;
        else if (choice == 6) p->transportId = pickTransport(*p);
        else if (choice == 7) p->hotelId = pickHotel(*p);
        else { p->guideId = pickGuide(*p); p->useGuide = true; }

        cout << "\n  New cost:\n";
        printCost(*p);
    }
    confirmTour(*p);
}

// ===========================================================================
// Itinerary: a printable text file written when a plan is booked.
// ===========================================================================

void TamsApp::showItinerary(const Plan& p, const string& bookingCode) {
    const Transport* t = lookup(transports, p.transportId);
    const Hotel* h = lookup(hotels, p.hotelId);
    const Guide* g = lookup(guides, p.guideId);

    ostringstream text;
    text << "TOUR ITINERARY - " << bookingCode << "\n"
         << string(60, '=') << "\n"
         << "Destination : " << destinationName(p.destId) << "\n"
         << "Tour type   : " << TOUR_TYPE_NAMES[p.tourType] << " (" << p.travellers << " traveller(s))\n"
         << "Travellers  : " << (p.members.empty() ? "-" : p.members) << "\n"
         << "Package     : " << (lookup(budgetPackages, p.packageId) ? budgetPackages.at(p.packageId).name : "-") << "\n"
         << "Dates       : " << formatDay(p.start) << " to " << formatDay(p.start + p.days - 1) << "\n\n";

    for (int day = 1; day <= p.days; ++day) {
        text << "Day " << day << " (" << formatDay(p.start + day - 1) << "): ";
        if (day == 1)
            text << "Arrival" << (p.usePickup ? " with airport pickup" : "") << ", transfer and hotel check-in";
        else if (day == p.days)
            text << "Breakfast, check-out and departure";
        else
            text << "Sightseeing and leisure in " << destinationName(p.destId);
        text << '\n';
    }

    text << "\nTransport : " << (p.useTransport && t ? t->type + " - " + t->category + " (" + t->name + ")" : "Not included") << '\n'
         << "Hotel     : " << (p.useHotel && h ? h->category + " - " + h->name : "Not included") << '\n'
         << "Guide     : " << (p.useGuide && g ? g->name : "Not included") << '\n'
         << "Total cost: " << money(calculateCost(p).total()) << '\n';

    cout << "\n  Itinerary:\n";
    showDocument(text.str());
    pressEnterToGoBack();
}

// ===========================================================================
// Availability and conflicts
// ===========================================================================

void TamsApp::checkAvailability() {
    if (!allowed(Permission::ManageLogistics)) return;
    const int destId = pickDestination();
    const Day from = readFutureDate("  From date");
    const Day to = from + readChoice("  Number of days", 1, 60) - 1;

    cout << "\n  Availability in " << destinationName(destId) << ", " << formatDay(from) << " to "
         << formatDay(to) << ":\n";
    for (const auto& entry : transports) {
        const Transport& t = entry.second;
        if (t.destId != destId) continue;
        cout << "    " << padRight(t.type + " " + t.category, 28) << padRight(t.name, 34)
             << max(0, freeUnits(t.slots, t.capacity, from, to)) << " of " << t.capacity << " seats free\n";
    }
    for (const auto& entry : hotels) {
        const Hotel& h = entry.second;
        if (h.destId != destId) continue;
        cout << "    " << padRight("Hotel " + h.category, 28) << padRight(h.name, 34)
             << max(0, freeUnits(h.slots, h.rooms, from, to)) << " of " << h.rooms << " rooms free\n";
    }
    for (const auto& entry : guides) {
        const Guide& g = entry.second;
        if (g.destId != destId) continue;
        cout << "    " << padRight("Guide", 28) << padRight(g.name, 34)
             << (freeUnits(g.slots, 1, from, to) > 0 ? "available" : "not available") << '\n';
    }
}

// A conflict is a resource used beyond its capacity on overlapping dates.
int TamsApp::countConflicts(const string& label, int capacity, const vector<Slot>& slots) {
    int found = 0;
    for (const Slot& s : slots) {
        int used = 0;
        for (const Slot& other : slots)
            if (overlaps(s.from, s.to, other.from, other.to)) used += other.qty;
        if (used > capacity) {
            found++;
            cout << "  CONFLICT: " << label << " is over capacity (" << used << " of " << capacity << ") from "
                 << formatDay(s.from) << " to " << formatDay(s.to) << '\n';
        }
    }
    return found;
}

void TamsApp::detectConflicts() {
    if (!allowed(Permission::ManageLogistics)) return;
    int found = 0;
    for (const auto& e : transports) found += countConflicts("Transport " + e.second.name, e.second.capacity, e.second.slots);
    for (const auto& e : hotels) found += countConflicts("Hotel " + e.second.name, e.second.rooms, e.second.slots);
    for (const auto& e : guides) found += countConflicts("Guide " + e.second.name, 1, e.second.slots);

    if (found == 0) cout << "  No scheduling conflicts found.\n";
    else cout << "  " << found << " conflict(s) found.\n";
}

// ===========================================================================
// Guide view: the plans assigned to the logged-in guide
// ===========================================================================

void TamsApp::viewAssignments() {
    if (!allowed(Permission::ViewAssignments)) return;
    const int guideId = me().guideId;
    if (guideId == 0) {
        cout << "  Your account is not linked to a guide record. Ask the administrator.\n";
        return;
    }
    bool any = false;
    for (const auto& entry : plans) {
        const Plan& p = entry.second;
        if (p.guideId != guideId || !p.useGuide || !p.booked || p.cancelled) continue;
        any = true;
        cout << "  Plan #" << p.id << " | " << destinationName(p.destId) << " | " << formatDay(p.start) << " to "
             << formatDay(p.start + p.days - 1) << " | " << p.travellers << " traveller(s) | "
             << (p.members.empty() ? "-" : p.members) << '\n';
    }
    if (!any) cout << "  No assignments yet.\n";
}
// ===========================================================================
// AI features (llama.cpp through AiAssistant).
// The program checks the inputs and calculates every price from the catalogue,
// using the same costing function as the rest of TAMS. The model writes
// the itinerary and tips around those figures. Answers the user marks as helpful
// are saved (AiMemory) and used as examples for similar questions later.
// ===========================================================================

namespace {

// Shows numbered labels and returns the chosen zero-based index. Typing 0 goes back.
int pickLabel(const vector<string>& labels) {
    for (size_t i = 0; i < labels.size(); ++i) cout << "  " << i + 1 << ". " << labels[i] << '\n';
    return readChoice("  Choose", 1, int(labels.size())) - 1;
}

const string PLANNER_SYSTEM_PROMPT =
    "You are the TAMS travel planner for Bangladesh. Use only the VERIFIED facts in the customer message. "
    "Never change, add or invent any BDT figure, price, bus, hotel or date. "
    "If the total is over budget, say so clearly and suggest the cheapest option from the facts. "
    "Answer in the language the customer used. Example conversations show style and layout only; "
    "their numbers may belong to other trips.";

}  // namespace

// Bus categories (for example Non-AC, AC) available from a destination.
vector<string> TamsApp::transportCategories(int destId) {
    vector<string> out;
    for (const auto& e : transports) {
        const Transport& t = e.second;
        if (t.destId != destId || t.type != "Bus") continue;
        if (find(out.begin(), out.end(), t.category) == out.end()) out.push_back(t.category);
    }
    return out;
}

// Hotel categories (for example Budget, 3-Star) available at a destination.
vector<string> TamsApp::hotelCategories(int destId) {
    vector<string> out;
    for (const auto& e : hotels) {
        const Hotel& h = e.second;
        if (h.destId != destId) continue;
        if (find(out.begin(), out.end(), h.category) == out.end()) out.push_back(h.category);
    }
    return out;
}

// Cheapest bus of one category at a destination (0 if none).
int TamsApp::cheapestTransportIn(int destId, const string& category) {
    int best = 0;
    for (const auto& e : transports) {
        const Transport& t = e.second;
        if (t.destId != destId || t.type != "Bus" || t.category != category) continue;
        if (best == 0 || t.pricePerPerson < transports.at(best).pricePerPerson) best = t.id;
    }
    return best;
}

// Cheapest hotel of one category at a destination (0 if none).
int TamsApp::cheapestHotelIn(int destId, const string& category) {
    int best = 0;
    for (const auto& e : hotels) {
        const Hotel& h = e.second;
        if (h.destId != destId || h.category != category) continue;
        if (best == 0 || h.ratePerNight < hotels.at(best).ratePerNight) best = h.id;
    }
    return best;
}

// Asks whether the answer was useful. Only a "yes" is saved for future examples.
bool TamsApp::askHelpful() {
    return yesNo("\n  Was this answer helpful? Helpful answers are saved and used for similar questions");
}

// Plans a tour: the customer chooses options from the catalogue, the program
// calculates the real costs, and the model writes the day-by-day plan around them.
void TamsApp::generateAiTourPlan() {
    if (!allowed(Permission::PlanTours)) return;

    cout << "\n========================================\n"
         << "      AI-DRIVEN SMART TOUR PLANNER\n"
         << "========================================\n";
    cout << "  Destination:\n";
    const int destId = pickDestination();
    const int days = readInt("  Duration in days (2-30): ", 2, 30);
    const int persons = readInt("  Number of persons (1-200): ", 1, 200);
    const double budget = readAmount("  Total budget (BDT): ", 1000);

    const vector<string> busCats = transportCategories(destId);
    if (busCats.empty()) {
        cout << "  No bus options are available for this destination.\n";
        return;
    }
    cout << "  Bus type:\n";
    const string busCategory = busCats[pickLabel(busCats)];

    const vector<string> hotelCats = hotelCategories(destId);
    if (hotelCats.empty()) {
        cout << "  No hotels are available for this destination.\n";
        return;
    }
    cout << "  Hotel category:\n";
    const string hotelCategory = hotelCats[pickLabel(hotelCats)];

    cout << "  Service level:\n";
    const int tier = pickLabel(vector<string>(TIER_NAMES, TIER_NAMES + 3));
    const string activities = readLine("  Activities you want (e.g. beach football, parasailing; Enter to skip): ");

    // Real figures from the catalogue. The model never produces these numbers.
    const int busId = cheapestTransportIn(destId, busCategory);
    const int hotelId = cheapestHotelIn(destId, hotelCategory);
    const int packageId = packageFor(destId, tier);
    if (!busId || !hotelId || !packageId) {
        cout << "  The catalogue has no complete option for these choices. Please choose other options.\n";
        return;
    }

    Plan p;
    p.destId = destId;
    p.travellers = persons;
    p.days = days;
    p.start = today() + 14;                // AI estimate for a departure two weeks ahead
    p.packageId = packageId;
    p.transportId = busId;
    p.hotelId = hotelId;
    p.useGuide = false;
    p.useMeals = true;
    p.usePickup = false;

    const Cost c = calculateCost(p);
    const double busReturn = c.transport;            // the return ticket costs the same as the outbound
    const double total = c.total() + busReturn;
    const int rooms = (persons + 1) / 2;
    const Transport& bus = transports.at(busId);
    const Hotel& hotel = hotels.at(hotelId);
    const BudgetPackage& pkg = budgetPackages.at(packageId);

    // Lowest-cost reference: the cheapest bus and hotel of the destination, with the same package.
    Plan cheapest = p;
    cheapest.transportId = cheapestTransport(destId);
    cheapest.hotelId = cheapestHotel(destId);
    const Cost cc = calculateCost(cheapest);
    const double cheapestTotal = cc.total() + cc.transport;

    ostringstream facts;
    facts << "VERIFIED CATALOGUE FACTS (BDT):\n"
          << "Destination: " << destinationName(destId) << ". Duration: " << days << " days (" << days - 1
          << " nights). Travellers: " << persons << ". Rooms: " << rooms << ".\n"
          << "Bus: " << bus.name << " (" << bus.category << "), " << formatAmount(bus.pricePerPerson)
          << " per person one way.\n"
          << "Hotel: " << hotel.name << " (" << hotel.category << "), " << formatAmount(hotel.ratePerNight)
          << " per room per night.\n"
          << "Budget package: " << pkg.name << " (" << TIER_NAMES[pkg.tier] << "). Meals "
          << formatAmount(pkg.mealsPerDay) << " per person per day. Other charges " << formatAmount(pkg.otherPerPerson)
          << " per person. Local guide not included.\n"
          << "Cost lines:\n"
          << "- Bus tickets, round trip: " << formatAmount(c.transport + busReturn) << "\n"
          << "- Hotel: " << formatAmount(c.hotel) << "\n"
          << "- Meals: " << formatAmount(c.meals) << "\n"
          << "- Other charges: " << formatAmount(c.other) << "\n"
          << "- TOTAL ESTIMATE: " << formatAmount(total) << "\n"
          << "Customer budget: " << formatAmount(budget) << "\n";
    if (total <= budget) facts << "Remaining budget: " << formatAmount(budget - total) << " (within budget).\n";
    else facts << "Over budget by: " << formatAmount(total - budget) << ".\n";
    facts << "Lowest possible total in this destination with the same package: " << formatAmount(cheapestTotal) << ".\n";

    cout << "\n" << facts.str();

    const string request = "Plan a " + to_string(days) + "-day tour to " + destinationName(destId) + " for "
                           + to_string(persons) + " persons, budget " + formatAmount(budget) + " BDT, "
                           + busCategory + " bus, " + hotelCategory + " hotel, " + TIER_NAMES[tier] + " service"
                           + (activities.empty() ? "" : ", activities: " + activities);

    const string userText = "Customer request: " + request + ".\n\n" + facts.str() +
                            "\nWrite the answer in this order:\n"
                            "1) Budget table using ONLY the cost lines above.\n"
                            "2) Day-by-day itinerary for " + to_string(days) + " days in " + destinationName(destId) + ".\n"
                            "3) Activities" + (activities.empty() ? "" : " (" + activities + ")") +
                            " with approximate times.\n"
                            "4) Three money-saving tips.\n"
                            "If the total is over budget, start with that fact.";

    // Few-shot examples: earlier answers the user found helpful for similar requests.
    vector<ChatMessage> messages{{"system", PLANNER_SYSTEM_PROMPT}};
    for (const MemoryExample& ex : aiMemory.recall(request, 2, 0.5)) {
        messages.push_back({"user", ex.question});
        messages.push_back({"assistant", ex.answer});
    }
    messages.push_back({"user", userText});

    cout << "\n[AI is writing the plan from the verified figures... please wait]\n";
    const AiReply reply = askLocalAI(messages, 0.3, 1200);
    if (!reply.ok) {
        cout << "  " << reply.text << '\n';
        return;
    }
    cout << "\n---------------- AI TOUR PLAN ----------------\n"
         << reply.text << "\n"
         << "----------------------------------------------\n";

    if (askHelpful()) {
        aiMemory.learn(request, reply.text);
        cout << "  Saved. Similar requests will use this answer as an example.\n";
    }
}

// ===========================================================================
// AI travel assistant (chat)
// Each customer message gets only the agency facts that are relevant to it
// (destination names, months, season words), so the model has less to copy
// from. The chat keeps the last few turns, so follow-ups such as "and in
// winter?" work. Nothing is saved unless the customer asks for it.
// ===========================================================================

namespace {

const string ASSISTANT_SYSTEM_PROMPT =
    "You are TAMS Assistant, a friendly helper for a tour agency in Bangladesh. "
    "Reply to exactly what the customer asked, in their own words and language. "
    "If they greet you, ask who you are, or chat, answer naturally and briefly; do not talk about destinations then. "
    "When the customer asks about trips, prices, dates or booking, use the reference facts if they are given. "
    "Quote prices and dates only from the reference facts, and never invent prices, dates or seats. "
    "If the facts do not answer the question, say so and suggest contacting the agency. "
    "Do not copy the reference facts word for word unless the customer asks for a list. "
    "Keep answers short (under 100 words) unless the customer asks for detail.";

const char* const MONTH_WORDS[12][2] = {
    {"january", "jan"},   {"february", "feb"}, {"march", "mar"},     {"april", "apr"},
    {"may", "may"},       {"june", "jun"},     {"july", "jul"},      {"august", "aug"},
    {"september", "sep"}, {"october", "oct"},  {"november", "nov"}, {"december", "dec"}};

string lowerText(string s) {
    transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return char(tolower(c)); });
    return s;
}

// Position of a whole word in the text (so "mar" does not match "market"), or npos.
size_t findWord(const string& text, const string& word, size_t from = 0) {
    size_t pos = text.find(word, from);
    while (pos != string::npos) {
        const bool leftOk = pos == 0 || !isalpha(static_cast<unsigned char>(text[pos - 1]));
        const size_t end = pos + word.size();
        const bool rightOk = end >= text.size() || !isalpha(static_cast<unsigned char>(text[end]));
        if (leftOk && rightOk) return pos;
        pos = text.find(word, pos + 1);
    }
    return string::npos;
}

// Months (1 to 12) named in a question, e.g. "in March", or a season word such as "winter".
set<int> monthsIn(const string& raw) {
    const string text = lowerText(raw);
    set<int> months;
    for (int m = 0; m < 12; ++m)
        if (findWord(text, MONTH_WORDS[m][0]) != string::npos || findWord(text, MONTH_WORDS[m][1]) != string::npos)
            months.insert(m + 1);

    // Bangladesh seasons: winter Dec-Feb, spring Feb-Apr, summer Apr-Jun, monsoon Jun-Sep, autumn Sep-Nov.
    auto addSeason = [&](const string& word, initializer_list<int> seasonMonths) {
        if (findWord(text, word) != string::npos) months.insert(seasonMonths);
    };
    addSeason("winter", {12, 1, 2});
    addSeason("spring", {2, 3, 4});
    addSeason("summer", {4, 5, 6});
    addSeason("monsoon", {6, 7, 8, 9});
    addSeason("rainy", {6, 7, 8, 9});
    addSeason("autumn", {9, 10, 11});
    return months;
}

// True when the message is about travel, prices, dates or booking. Greetings, questions
// about the assistant, and general chat get no agency facts, so the reply is not forced
// to talk about destinations.
bool needsAgencyFacts(const string& raw) {
    static const set<string> TRAVEL_WORDS = {
        "tour", "tours", "trip", "trips", "travel", "destination", "destinations", "visit", "beach", "hill",
        "hills", "forest", "tea", "price", "prices", "cost", "costs", "budget", "package", "packages", "hotel",
        "hotels", "room", "rooms", "transport", "bus", "train", "plane", "flight", "flights", "car", "jeep",
        "book", "booking", "pay", "payment", "deposit", "cancel", "cancellation", "refund", "seat", "seats",
        "departure", "date", "dates", "day", "days", "night", "nights", "visa", "study", "hajj", "umrah",
        "insurance", "cheap", "cheapest", "expensive", "recommend", "suggest", "holiday", "vacation",
        "season", "weather", "winter", "summer", "monsoon", "rainy", "spring", "autumn", "where", "much",
        "sylhet", "bandarban", "sundarbans", "cox", "martin", "srimangal", "dubai", "kuala", "lumpur",
        "malaysia", "thailand", "bangladesh"};
    const string text = lowerText(raw);
    string word;
    for (unsigned char c : text + " ") {
        if (isalpha(c)) {
            word += static_cast<char>(c);
            continue;
        }
        if (TRAVEL_WORDS.count(word)) return true;
        word.clear();
    }
    return !monthsIn(raw).empty();
}

// Removes role labels the model sometimes repeats at the start of its reply.
string cleanReply(string text) {
    const char* labels[] = {"AI:", "Assistant:", "TAMS Assistant:", "Customer:", "You:"};
    bool changed = true;
    while (changed) {
        changed = false;
        text = text.substr(text.find_first_not_of(" \t\r\n") == string::npos
                               ? text.size() : text.find_first_not_of(" \t\r\n"));
        for (const char* label : labels) {
            const size_t n = strlen(label);
            if (text.compare(0, n, label) == 0) {
                text = text.substr(n);
                changed = true;
            }
        }
    }
    return text;
}

// Months covered by a season text such as "October to March". The range may wrap over New Year.
set<int> monthRange(const string& seasons) {
    const string text = lowerText(seasons);
    vector<pair<size_t, int>> found;                     // (position in text, month)
    for (int m = 0; m < 12; ++m) {
        size_t pos = findWord(text, MONTH_WORDS[m][0]);
        if (pos == string::npos) pos = findWord(text, MONTH_WORDS[m][1]);
        if (pos != string::npos) found.push_back({pos, m + 1});
    }
    sort(found.begin(), found.end());

    set<int> months;
    if (found.empty()) return months;
    if (found.size() == 1) {
        months.insert(found[0].second);
        return months;
    }
    const int last = found[1].second;
    for (int m = found[0].second;; m = m % 12 + 1) {
        months.insert(m);
        if (m == last) break;
    }
    return months;
}

}  // namespace

// Facts for one customer message: the destinations that match its name, season or
// keywords, with real prices from the catalogue. Also the booking rules when relevant.
string TamsApp::relevantFacts(const string& question) {
    const string q = lowerText(question);
    const set<int> wanted = monthsIn(question);

    vector<pair<int, const Destination*>> scored;
    for (const auto& e : destinations) {
        const Destination& d = e.second;
        if (!d.active) continue;
        int score = 0;
        if (q.find(lowerText(d.name)) != string::npos) score += 5;          // name mentioned
        if (!wanted.empty()) {
            const set<int> months = monthRange(d.seasons);
            for (int m : wanted)
                if (months.count(m)) {
                    score += 3;                                              // right season
                    break;
                }
        }
        scored.push_back({score, &d});
    }
    stable_sort(scored.begin(), scored.end(), [](const auto& a, const auto& b) { return a.first > b.first; });

    const size_t MAX_DESTINATIONS = 4;
    vector<const Destination*> chosen;
    for (const auto& s : scored)
        if (s.first > 0 && chosen.size() < MAX_DESTINATIONS) chosen.push_back(s.second);
    if (chosen.empty())                                                      // general question: show a few
        for (const auto& s : scored)
            if (chosen.size() < MAX_DESTINATIONS) chosen.push_back(s.second);

    ostringstream o;
    for (const Destination* d : chosen) {
        o << "Destination: " << d->name << ". " << d->description << " Best seasons: " << d->seasons << ".\n";
        if (const int t = cheapestTransport(d->id); t != 0) {
            const Transport& tr = transports.at(t);
            o << "  Cheapest transport: " << tr.name << " (" << tr.type << ", " << tr.category << "), "
              << formatAmount(tr.pricePerPerson) << " BDT per person one way.\n";
        }
        if (const int h = cheapestHotel(d->id); h != 0) {
            const Hotel& ho = hotels.at(h);
            o << "  Cheapest hotel: " << ho.name << " (" << ho.category << "), " << formatAmount(ho.ratePerNight)
              << " BDT per room per night.\n";
        }
        o << "  Budget packages:";
        for (const auto& e : budgetPackages)
            if (e.second.destId == d->id && e.second.active) o << " " << e.second.name << ";";
        o << "\n";
        for (const auto& e : tours) {
            const Tour& t = e.second;
            if (t.destination != d->name) continue;
            o << "  Fixed tour: " << t.name << " (" << t.days << " days, " << formatAmount(t.pricePerPerson)
              << " BDT per person). Upcoming departures:";
            for (const auto& dep : t.departures)
                if (dep.date >= today()) o << " " << formatDay(dep.date) << " (" << dep.seatsLeft << " seats left);";
            o << "\n";
        }
    }

    // Other active destinations, so the model can compare when asked.
    o << "Other destinations: ";
    bool any = false;
    for (const auto& e : destinations) {
        const Destination& d = e.second;
        if (!d.active || find(chosen.begin(), chosen.end(), &d) != chosen.end()) continue;
        o << (any ? ", " : "") << d.name << " (" << d.seasons << ")";
        any = true;
    }
    o << (any ? "." : "none.") << "\n";

    const string lower = q;
    if (lower.find("cancel") != string::npos || lower.find("refund") != string::npos ||
        lower.find("deposit") != string::npos || lower.find("pay") != string::npos ||
        lower.find("book") != string::npos) {
        o << "Booking rules: a 30% deposit confirms a booking. Cancellation refund is 90% if cancelled 30 or more "
             "days before departure, 50% if 15 to 29 days before, and nothing under 15 days.\n";
    }
    return o.str();
}

// Chat with the AI travel assistant. Type a message and read the reply. Type "good"
// to save the last answer, or "done" to finish. Saved answers help similar questions.
void TamsApp::askAiAssistant() {
    if (!allowed(Permission::ManageOwnBookings)) return;

    cout << "\n  AI travel assistant. Ask about our destinations, tours and booking rules.\n"
         << "  Commands: 'good' saves the last answer, 'done' finishes the chat.\n";

    vector<ChatMessage> history;             // customer and assistant turns (facts are not stored in history)
    string lastQuestion, lastAnswer;
    bool lastSaved = false;

    while (true) {
        const string input = readLine("\n  You: ");
        if (input == "done" || input == "0") break;
        if (input.empty()) continue;

        if (input == "good") {
            if (lastAnswer.empty()) {
                cout << "  Ask a question first.\n";
            } else if (lastSaved) {
                cout << "  That answer is already saved.\n";
            } else {
                aiMemory.learn(lastQuestion, lastAnswer);
                lastSaved = true;
                cout << "  Saved. Similar questions will use this answer.\n";
            }
            continue;
        }

        vector<ChatMessage> messages{{"system", ASSISTANT_SYSTEM_PROMPT}};

        // A saved answer is reused only for a near-identical question (similarity 0.9 or more).
        for (const MemoryExample& ex : aiMemory.recall(input, 1, 0.9)) {
            messages.push_back({"user", ex.question});
            messages.push_back({"assistant", ex.answer});
        }

        // The last six turns give context for follow-up questions.
        const size_t MAX_TURNS = 6;
        const size_t start = history.size() > MAX_TURNS ? history.size() - MAX_TURNS : 0;
        messages.insert(messages.end(), history.begin() + long(start), history.end());

        // Agency facts are added only for travel questions; the customer's message comes last.
        string userText;
        if (needsAgencyFacts(input))
            userText = "Reference facts (use only if they answer the question):\n" + relevantFacts(input) + "\n";
        userText += "Customer says: " + input;
        messages.push_back({"user", userText});

        cout << "\n  [AI is thinking...]\n";
        const AiReply reply = askLocalAI(messages, 0.6, 400);
        if (!reply.ok) {
            cout << "  " << reply.text << '\n';
            continue;
        }
        const string answer = cleanReply(reply.text);
        if (answer.empty()) {
            cout << "  AI: Sorry, I did not catch that. Could you ask again in a different way?\n";
            continue;
        }
        cout << "\n  AI: " << answer << "\n";

        history.push_back({"user", input});
        history.push_back({"assistant", answer});
        lastQuestion = input;
        lastAnswer = answer;
        lastSaved = false;
    }

    // Before leaving, ask once about the last answer if it was not already saved.
    if (!lastAnswer.empty() && !lastSaved &&
        yesNo("\n  Were you satisfied with the last answer? Saved answers help similar questions")) {
        aiMemory.learn(lastQuestion, lastAnswer);
        cout << "  Saved.\n";
    }
}

}  // namespace tams
