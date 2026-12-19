// International.cpp - international services: international
// tour catalogue, study-abroad applications, Hajj/Umrah registration and
// tracking of visas and documents with deadline alerts.
#include "TamsApp.h"
#include "Security.h"

#include <algorithm>
#include <iostream>

using namespace std;

namespace tams {

// ===========================================================================
// Customer menu for international services
// ===========================================================================

void TamsApp::internationalMenu() {
    runMenu("International Services", {
        {"Browse and book international tours", [this] { bookTour(true); }},
        {"Study-abroad application", [this] { applyStudyAbroad(); }},
        {"Hajj / Umrah registration", [this] { registerPilgrim(); }},
        {"My registrations, visa and document status", [this] { myRegistrations(); }},
    }, "Back");
}

// Administrator menu for the international catalogue.
void TamsApp::adminInternationalMenu() {
    runMenu("International catalogue", {
        {"Add international tour", [this] { addInternationalTour(); }},
        {"Add departure date to a tour", [this] { addDeparture(); }},
        {"Add hotel or transfer upgrade to a tour", [this] { addTourOption(); }},
        {"Add study-abroad programme", [this] { addProgramme(); }},
        {"Add Hajj or Umrah package", [this] { addPilgrimPackage(); }},
    }, "Back");
}

// a passport number is mandatory for international services.
bool TamsApp::requirePassport() {
    if (!me().passport.empty()) return true;
    cout << "  A passport number is required for international services. Add it under My profile first.\n";
    return false;
}

bool TamsApp::alreadyRegistered(RegCategory category, int refId) {
    for (const auto& entry : registrations) {
        const Registration& r = entry.second;
        if (r.userId == currentUserId && r.category == category && r.refId == refId
            && r.applicationStatus != "Cancelled")
            return true;
    }
    return false;
}

// ===========================================================================
// Administrator catalogue maintenance
// ===========================================================================

// international tour with visa information, required documents and the first departure.
void TamsApp::addInternationalTour() {
    if (!allowed(Permission::ManageTours)) return;
    Tour t;
    t.name = readRequired("  Tour name: ");
    t.destination = readRequired("  Destination city: ");
    t.country = readRequired("  Country: ");
    t.days = readInt("  Duration (1-30 days): ", 1, 30);
    t.pricePerPerson = readAmount("  Price per person (BDT): ", 0.01);
    t.international = true;
    t.visaInfo = readRequired("  Visa requirement information: ");
    t.requiredDocs = splitCsv(readRequired("  Travel documents, comma separated: "));
    const Day first = readFutureDate("  First departure date");
    t.departures.push_back({first, readInt("  Seats (1-500): ", 1, 500)});
    store(tours, t);
    audit("INTERNATIONAL TOUR ADDED: " + t.name);
    cout << "  International tour added.\n";
}

void TamsApp::addDeparture() {
    if (!allowed(Permission::ManageTours)) return;
    for (const auto& entry : tours)
        cout << "  #" << entry.first << "  " << entry.second.name << " (" << entry.second.destination << ")\n";
    const auto it = tours.find(readInt("  Tour number: ", 1, 1000000));
    if (it == tours.end()) {
        cout << "  No tour with that number.\n";
        return;
    }
    Tour& t = it->second;
    const Day date = readFutureDate("  Departure date");
    for (const auto& d : t.departures)
        if (d.date == date) {
            cout << "  That departure already exists.\n";
            return;
        }
    t.departures.push_back({date, readInt("  Seats (1-500): ", 1, 500)});
    sort(t.departures.begin(), t.departures.end(),
         [](const Departure& a, const Departure& b) { return a.date < b.date; });
    cout << "  Departure added.\n";
}

// Admin adds a hotel upgrade (per night per person) or a transfer upgrade (per person) to a tour.
void TamsApp::addTourOption() {
    if (!allowed(Permission::ManageTours)) return;
    vector<Tour*> list;
    for (auto& entry : tours) {
        if (!entry.second.international) continue;
        list.push_back(&entry.second);
        cout << "  " << list.size() << ". " << entry.second.name << " (" << entry.second.country << ")\n";
    }
    if (list.empty()) {
        cout << "  No international tours yet.\n";
        return;
    }
    Tour& t = *list[readChoice("  Choose tour", 1, int(list.size())) - 1];
    const bool isHotel = readInt("  1. Hotel  2. Transfer: ", 1, 2) == 1;
    Option o;
    o.name = readRequired("  Option name: ");
    o.price = readAmount(isHotel ? "  Price per night per person (BDT): " : "  Price per person (BDT): ", 0);
    (isHotel ? t.hotelOptions : t.transportOptions).push_back(o);
    audit("TOUR OPTION ADDED: " + o.name + " to " + t.name);
    cout << "  Option added.\n";
}

// programme catalogue entry.
void TamsApp::addProgramme() {
    if (!allowed(Permission::ManageProgrammes)) return;
    StudyProgramme p;
    p.name = readRequired("  Programme name: ");
    p.institution = readRequired("  Institution: ");
    p.country = readRequired("  Country: ");
    p.tuitionBdt = readAmount("  Tuition (BDT): ", 0);
    p.deadline = readFutureDate("  Application deadline");
    p.requiredDocs = splitCsv(readRequired("  Required documents, comma separated: "));
    store(programmes, p);
    cout << "  Programme added.\n";
}

// Hajj or Umrah package.
void TamsApp::addPilgrimPackage() {
    if (!allowed(Permission::ManagePilgrimPackages)) return;
    PilgrimPackage pk;
    pk.type = readInt("  1. Hajj  2. Umrah: ", 1, 2) == 1 ? RegCategory::Hajj : RegCategory::Umrah;
    pk.name = readRequired("  Package name: ");
    pk.accommodation = readRequired("  Accommodation: ");
    pk.transportSchedule = readRequired("  Transport schedule: ");
    pk.priceBdt = readAmount("  Package price (BDT): ", 0);
    pk.days = readInt("  Duration (1-60 days): ", 1, 60);
    pk.groupCapacity = readInt("  Group capacity (1-100): ", 1, 100);
    pk.departure = readFutureDate("  Departure date");
    pk.requiredDocs = pilgrimDocuments();
    store(pilgrimPackages, pk);
    cout << "  Package added.\n";
}

// ===========================================================================
// Study abroad
// ===========================================================================

void TamsApp::applyStudyAbroad() {
    if (!allowed(Permission::ApplyInternational) || !requirePassport()) return;
    vector<int> shown;
    for (const auto& entry : programmes) {
        const StudyProgramme& p = entry.second;
        if (p.deadline < today()) continue;
        shown.push_back(p.id);
        cout << "  " << shown.size() << ". " << p.name << " - " << p.institution << " (" << p.country
             << "), tuition " << money(p.tuitionBdt) << ", deadline " << formatDay(p.deadline) << '\n';
    }
    if (shown.empty()) {
        cout << "  No programmes are open for application.\n";
        return;
    }
    const StudyProgramme& pr = programmes.at(shown[readChoice("  Select programme", 1, int(shown.size())) - 1]);
    if (alreadyRegistered(RegCategory::StudyAbroad, pr.id)) {
        cout << "  You have already applied to this programme.\n";
        return;
    }
    Registration r;
    r.userId = currentUserId;
    r.category = RegCategory::StudyAbroad;
    r.refId = pr.id;
    r.programme = pr.name;
    r.institution = pr.institution;
    r.country = pr.country;
    r.passport = me().passport;
    r.deadline = pr.deadline;
    r.applicationStatus = "Submitted";
    r.visaStatus = VISA_STATUSES[0];
    r.docs = toDocs(pr.requiredDocs);
    const int id = store(registrations, r);
    notify(currentUserId, "Application #" + to_string(id) + " submitted to " + pr.institution
                          + ". Documents are due by " + formatDay(pr.deadline) + ".");
    cout << "  Application #" << id << " submitted to " << pr.institution << ".\n";
}

// ===========================================================================
// Hajj and Umrah
// ===========================================================================

// Pilgrims fill groups of groupCapacity in registration order.
void TamsApp::registerPilgrim() {
    if (!allowed(Permission::ApplyInternational) || !requirePassport()) return;
    vector<int> shown;
    for (const auto& entry : pilgrimPackages) {
        const PilgrimPackage& pk = entry.second;
        if (pk.departure < today()) continue;
        shown.push_back(pk.id);
        cout << "  " << shown.size() << ". " << CATEGORY_NAMES[int(pk.type)] << ": " << pk.name
             << " - departs " << formatDay(pk.departure) << ", " << pk.days << " days, fee "
             << money(pk.priceBdt) << ", group size " << pk.groupCapacity << '\n';
    }
    if (shown.empty()) {
        cout << "  No Hajj or Umrah packages are available.\n";
        return;
    }
    const PilgrimPackage& pk = pilgrimPackages.at(shown[readChoice("  Select package", 1, int(shown.size())) - 1]);
    if (alreadyRegistered(pk.type, pk.id)) {
        cout << "  You are already registered for this package.\n";
        return;
    }

    int enrolled = 0;
    for (const auto& entry : registrations)
        if (entry.second.category == pk.type && entry.second.refId == pk.id) ++enrolled;
    const int groupNo = enrolled / pk.groupCapacity + 1;

    Registration r;
    r.userId = currentUserId;
    r.category = pk.type;
    r.refId = pk.id;
    r.programme = pk.name;
    r.country = "Saudi Arabia";
    r.passport = me().passport;
    r.deadline = pk.departure - PILGRIM_DOCUMENT_LEAD_DAYS;
    r.applicationStatus = "Submitted";
    r.visaStatus = VISA_STATUSES[0];
    r.docs = toDocs(pk.requiredDocs);
    r.groupCode = toUpper(CATEGORY_NAMES[int(pk.type)]) + "-" + to_string(pk.id) + "-G" + to_string(groupNo);
    r.accommodation = pk.accommodation;
    r.transportSchedule = pk.transportSchedule;
    const int id = store(registrations, r);
    notify(currentUserId, "Registered #" + to_string(id) + " in group " + r.groupCode
                          + ". Documents are due by " + formatDay(r.deadline) + ".");
    cout << "  Registered #" << id << " in group " << r.groupCode << ".\n"
         << "  Accommodation: " << r.accommodation << "\n  Transport    : " << r.transportSchedule << '\n';
}

// ===========================================================================
// Registration status for the customer
// ===========================================================================

void TamsApp::myRegistrations() {
    if (!allowed(Permission::ApplyInternational)) return;
    bool any = false;
    for (const auto& entry : registrations) {
        if (entry.second.userId != currentUserId) continue;
        any = true;
        printRegistration(entry.second);
    }
    if (!any) cout << "  You have no registrations yet.\n";
}

void TamsApp::printRegistration(const Registration& r) {
    cout << "\n  #" << r.id << "  " << CATEGORY_NAMES[int(r.category)] << " - " << r.programme << '\n'
         << "      Application : " << r.applicationStatus << '\n'
         << "      Visa        : " << r.visaStatus << '\n'
         << "      Deadline    : " << formatDay(r.deadline) << " (" << daysLeftText(r.deadline) << ")\n"
         << "      Passport    : " << maskStoredPassport(r.passport) << '\n';
    if (!r.groupCode.empty())
        cout << "      Group       : " << r.groupCode << "\n      Accommodation: " << r.accommodation
             << "\n      Transport    : " << r.transportSchedule << '\n';
    cout << "      Documents   :\n";
    for (const auto& d : r.docs)
        cout << "        - " << d.name << ": "
             << (d.verified ? "verified" : d.received ? "received, awaiting verification" : "MISSING") << '\n';
}

// alerts the logged-in user about missing documents close to, or past, a deadline.
// Each registration sends at most one alert per day.
void TamsApp::checkDocumentAlerts() {
    for (auto& entry : registrations) {
        Registration& r = entry.second;
        if (r.userId != currentUserId || missingDocNames(r).empty()) continue;
        if (r.deadline - today() > DOCUMENT_ALERT_DAYS || r.lastAlert == today()) continue;
        notify(r.userId, documentAlertText(r));
        r.lastAlert = today();
    }
}

// ===========================================================================
// Staff: verification and status tracking
// ===========================================================================

void TamsApp::processRegistrations() {
    if (!allowed(Permission::ProcessRegistrations)) return;
    if (registrations.empty()) {
        cout << "  No registrations yet.\n";
        return;
    }
    for (const auto& entry : registrations) {
        const Registration& r = entry.second;
        cout << "  #" << r.id << "  " << fullNameOf(r.userId) << " | " << CATEGORY_NAMES[int(r.category)]
             << " | " << r.programme << " | " << r.applicationStatus << " | visa: " << r.visaStatus
             << " | missing: " << missingDocNames(r).size() << '\n';
    }
    const auto it = registrations.find(readInt("  Registration number: ", 1, 1000000));
    if (it == registrations.end()) {
        cout << "  No registration with that number.\n";
        return;
    }
    Registration* r = &it->second;
    runMenu("Registration #" + to_string(r->id) + " - " + r->programme, {
        {"Show details (passport masked)", [this, r] { printRegistration(*r); }},
        {"Verify documents", [this, r] { verifyDocuments(*r); }},
        {"Update application status", [this, r] { setApplicationStatus(*r); }},
        {"Update visa status", [this, r] { setVisaStatus(*r); }},
        {"Send missing-document reminder", [this, r] { sendMissingReminder(*r); }},
    }, "Back");
}

void TamsApp::verifyDocuments(Registration& r) {
    for (auto& d : r.docs) {
        cout << "  " << d.name << '\n';
        d.received = yesNo("    Received?");
        d.verified = d.received && yesNo("    Verified as authentic and valid?");
    }
    const auto missing = missingDocNames(r);
    if (missing.empty()) notify(r.userId, "All documents for registration #" + to_string(r.id) + " are received.");
    else notify(r.userId, documentAlertText(r));
    cout << "  Missing items: " << (missing.empty() ? "none" : join(missing)) << '\n';
}

void TamsApp::setApplicationStatus(Registration& r) {
    for (size_t i = 0; i < std::size(APPLICATION_STATUSES); ++i)
        cout << "  " << i + 1 << ". " << APPLICATION_STATUSES[i] << '\n';
    r.applicationStatus = APPLICATION_STATUSES[readInt("  Select status: ", 1,
                                                       int(std::size(APPLICATION_STATUSES))) - 1];
    notify(r.userId, "Application #" + to_string(r.id) + " is now: " + r.applicationStatus + ".");
    cout << "  Application status updated and the applicant notified.\n";
}

// visa tracking.
void TamsApp::setVisaStatus(Registration& r) {
    for (size_t i = 0; i < std::size(VISA_STATUSES); ++i) cout << "  " << i + 1 << ". " << VISA_STATUSES[i] << '\n';
    r.visaStatus = VISA_STATUSES[readInt("  Select status: ", 1, int(std::size(VISA_STATUSES))) - 1];
    notify(r.userId, "Visa status for registration #" + to_string(r.id) + " is now: " + r.visaStatus + ".");
    cout << "  Visa status updated and the applicant notified.\n";
}

// reminder for documents still missing.
void TamsApp::sendMissingReminder(Registration& r) {
    if (missingDocNames(r).empty()) {
        cout << "  All documents are already received.\n";
        return;
    }
    notify(r.userId, documentAlertText(r));
    cout << "  Reminder sent to the applicant.\n";
}

}  // namespace tams
