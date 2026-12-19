// Models.h - enumerations, business constants, data records and the money rules
// shared by all modules. Money is stored in BDT (the base currency) and converted
// for display only.
#pragma once

#include <ctime>
#include <functional>
#include <iterator>
#include <string>
#include <vector>

#include "Common.h"

namespace tams {

// ===========================================================================
// Business rules
// ===========================================================================
constexpr double INSURANCE_PER_TRAVELLER = 2500.0;  // BDT per traveller
constexpr double DEPOSIT_RATE = 0.30;               // confirmed once 30% is paid
constexpr int MAX_TRAVELLERS = 10;                  // travellers on one fixed-departure booking
constexpr double PICKUP_FEE = 1500;                 // airport pick-up per trip, BDT
constexpr int MIN_PASSPORT_LENGTH = 6;              // passport format
constexpr int MAX_PASSPORT_LENGTH = 9;
constexpr int MIN_PASSWORD_LENGTH = 8;              // password policy
constexpr int MAX_LOGIN_ATTEMPTS = 5;               // brute-force protection
constexpr int LOCKOUT_SECONDS = 300;
constexpr int DOCUMENT_ALERT_DAYS = 30;             // alert window before a deadline
constexpr int TRAVEL_DOCUMENT_LEAD_DAYS = 14;       // international documents due before travel
constexpr int PILGRIM_DOCUMENT_LEAD_DAYS = 45;      // Hajj/Umrah documents due before departure
constexpr int MIN_DAYS_FOR_DATE_CHANGE = 7;         // change cut-off

// ===========================================================================
// Enumerations
// ===========================================================================
enum class Role { Customer, Staff, Admin, Accountant, Guide };

// every protected action checks one of these permissions.
enum class Permission {
    // customer
    BookTour, ManageOwnBookings, ApplyInternational,
    // travel planner (staff)
    PlanTours, ManageLogistics, ViewAllBookings, ProcessRegistrations,
    // accountant
    RecordPayments, ProcessRefunds, GenerateInvoices, ViewReports,
    // administrator
    ManageCatalogue, ManageTours, ManageProgrammes, ManagePilgrimPackages,
    ManagePromos, ManageRates, ManageStaff, ViewAudit,
    // local guide
    ViewAssignments
};

enum class BookingStatus { Pending, Confirmed, Cancelled };
enum class BookingKind { FixedTour, CustomTour };          // departure-based tour or tailor-made plan
enum class RegCategory { InternationalTour, StudyAbroad, Hajj, Umrah };

// Display names. Indexes match the enum values above.
inline const std::string ROLE_NAMES[] = {"Customer", "Staff", "Administrator", "Accountant", "Local Guide"};
inline const std::string BOOKING_STATUS_NAMES[] = {"Pending", "Confirmed", "Cancelled"};
inline const std::string CATEGORY_NAMES[] = {"International tour", "Study abroad", "Hajj", "Umrah"};
inline const std::string APPLICATION_STATUSES[] = {"Booked", "Submitted", "Under review", "Accepted", "Rejected", "Cancelled"};
inline const std::string VISA_STATUSES[] = {"Not started", "Submitted", "Approved", "Rejected"};
inline const std::string TIER_NAMES[] = {"Economy", "Standard", "Premium"};
inline const std::string TOUR_TYPE_NAMES[] = {"Single", "Family", "Group"};
inline const std::string TRANSPORT_TYPES[] = {"Bus", "Train", "Plane", "Jeep", "Ship"};
inline const std::string HOTEL_CATEGORIES[] = {"Budget", "3-Star", "4-Star", "5-Star", "Resort"};

// ===========================================================================
// Users
// ===========================================================================
struct User {
    int id = 0;
    std::string username, salt, passwordHash, fullName, phone, passport;
    std::string currency = "BDT";          // preferred display currency
    Role role = Role::Customer;
    int guideId = 0;                       // for Local Guide accounts: the guide record they are linked to
    int failedLogins = 0;
    std::time_t lockedUntil = 0;
};

struct Notice {
    int userId = 0;
    std::string text;
};

// ===========================================================================
// Destinations, budget packages and logistics
// ===========================================================================

// A period when a resource is already used. qty is seats, rooms or guides.
// bookingId is 0 for manual blocks such as leave.
struct Slot {
    Day from = 0, to = 0;
    int qty = 0;
    int bookingId = 0;
};

struct Destination {
    int id = 0;
    std::string name, description, seasons;
    bool active = true;
};

// Budget package: the cost of guide, meals and other charges for one tier.
struct BudgetPackage {
    int id = 0, destId = 0;
    int tier = 0;                          // index into TIER_NAMES
    std::string name;
    double guidePerDay = 0, mealsPerDay = 0, otherPerPerson = 0;   // BDT
    bool active = true;
};

struct Transport {
    int id = 0, destId = 0;
    std::string type, category, name;
    int capacity = 0;                      // seats
    double pricePerPerson = 0;             // BDT
    std::vector<Slot> slots;
};

struct Hotel {
    int id = 0, destId = 0;
    std::string category, name;
    int rooms = 0;
    double ratePerNight = 0;               // BDT per room
    std::vector<Slot> slots;
};

struct Guide {
    int id = 0, destId = 0;
    std::string name, languages;
    std::vector<Slot> slots;
};

// ===========================================================================
// Tour plans and costs
// ===========================================================================
struct Plan {
    int id = 0, userId = 0, destId = 0;
    int tourType = 0;                      // 0 Single, 1 Family, 2 Group
    int travellers = 1, days = 2;
    int packageId = 0;                     // budget package chosen
    Day start = 0;
    std::string members;                   // traveller names
    int transportId = 0, hotelId = 0, guideId = 0;
    bool useTransport = true, useHotel = true, useGuide = false;
    bool useMeals = true, usePickup = false;
    bool booked = false, cancelled = false;
};

struct Cost {
    double transport = 0, hotel = 0, guide = 0, meals = 0, other = 0, pickup = 0;
    double discount = 0;                   // group discount, taken off the total
    double total() const { return transport + hotel + guide + meals + other + pickup - discount; }
};

// Prices change with the travel date and the group size.
// Peak season, weekend departures and last-minute bookings raise the price;
// the monsoon low season lowers it.
struct DemandFactors {
    double season = 1.0, weekend = 1.0, lastMinute = 1.0;
    double combined() const { return season * weekend * lastMinute; }
};

inline DemandFactors demandFor(Day start) {
    DemandFactors f;
    const int month = std::stoi(formatDay(start).substr(5, 2));
    if (month == 10 || month == 11 || month == 12 || month == 1 || month == 2) f.season = 1.15;
    else if (month >= 6 && month <= 8)                                         f.season = 0.85;

    const int weekday = static_cast<int>(((start % 7) + 7 + 4) % 7);   // 0 = Sunday, 5 = Friday, 6 = Saturday
    if (weekday == 5 || weekday == 6) f.weekend = 1.05;

    const Day ahead = start - today();
    if (ahead >= 0 && ahead < 7) f.lastMinute = 1.05;
    return f;
}

// Plain-language reason for the current demand factor, shown to the customer.
inline std::string demandText(const DemandFactors& f) {
    std::string out;
    if (f.season > 1.0) out += "peak season";
    else if (f.season < 1.0) out += "low monsoon season";
    else out += "normal season";
    if (f.weekend > 1.0) out += ", weekend departure";
    if (f.lastMinute > 1.0) out += ", last-minute booking";
    return out;
}

// Group discount for the number of travellers.
inline double groupDiscountRate(int travellers) {
    if (travellers >= 20) return 0.08;
    if (travellers >= 10) return 0.05;
    if (travellers >= 5)  return 0.03;
    return 0.0;
}

// ===========================================================================
// Fixed-departure tours and international packages
// ===========================================================================
struct Departure {
    Day date = 0;
    int seatsLeft = 0;
};

// An optional upgrade for an international tour, added by the administrator.
struct Option {
    std::string name;
    double price = 0;                      // BDT; per night per person for hotels, per person for transport
};

struct Tour {
    int id = 0;
    std::string name, destination, country;
    int days = 1;
    double pricePerPerson = 0;             // BDT
    bool international = false;
    std::string visaInfo;                  // visa requirement information
    std::vector<std::string> requiredDocs;
    std::vector<Departure> departures;
    std::vector<Option> hotelOptions, transportOptions;
};

// ===========================================================================
// Bookings, payments and promotions
// ===========================================================================
struct Payment {
    double amount = 0;                     // BDT
    std::string method;
    Day date = 0;
    bool isRefund = false;
};

struct Promo {
    std::string code;
    int percent = 0;
    Day expiry = 0;
};

struct Booking {
    int id = 0, userId = 0, tourId = 0, planId = 0;
    int travellers = 1, days = 1, registrationId = 0;
    BookingKind kind = BookingKind::FixedTour;
    BookingStatus status = BookingStatus::Pending;
    Day departure = 0, bookedOn = 0;
    double subtotalBdt = 0;                // price locked at booking time
    double insuranceBdt = 0, discountBdt = 0, refundDueBdt = 0;
    std::string code, title, destination, promoCode, extras;
    std::vector<Payment> payments;
};

// a rating left by the customer after a completed tour.
struct Feedback {
    int id = 0, userId = 0, bookingId = 0, rating = 0;
    std::string comment;
};

// ===========================================================================
// International services: study abroad, Hajj/Umrah and visa tracking
// ===========================================================================
struct DocItem {
    std::string name;
    bool received = false, verified = false;
};

struct Registration {
    int id = 0, userId = 0, refId = 0, bookingId = 0;
    RegCategory category = RegCategory::StudyAbroad;
    std::string programme, institution, country, passport;
    Day deadline = 0;
    Day lastAlert = -1;                    // day the last missing-document alert was sent
    std::string applicationStatus = "Submitted", visaStatus = "Not started";
    std::vector<DocItem> docs;
    std::string groupCode, accommodation, transportSchedule;
};

struct StudyProgramme {
    int id = 0;
    std::string name, institution, country;
    double tuitionBdt = 0;
    Day deadline = 0;
    std::vector<std::string> requiredDocs;
};

struct PilgrimPackage {
    int id = 0;
    RegCategory type = RegCategory::Hajj;  // Hajj or Umrah
    std::string name, accommodation, transportSchedule;
    double priceBdt = 0;
    int days = 1, groupCapacity = 1;
    Day departure = 0;
    std::vector<std::string> requiredDocs;
};

// ===========================================================================
// Menus
// ===========================================================================
struct MenuItem {
    std::string label;
    std::function<void()> action;
};

// ===========================================================================
// Money and booking calculations. One set of functions feeds screens,
// receipts, invoices and reports, so they always agree.
// ===========================================================================
inline double subtotalOf(const Booking& b) { return round2(b.subtotalBdt); }

inline double totalOf(const Booking& b) { return round2(b.subtotalBdt + b.insuranceBdt - b.discountBdt); }

// Payments received minus refunds paid.
inline double netPaid(const Booking& b) {
    double sum = 0;
    for (const auto& p : b.payments) sum += p.isRefund ? -p.amount : p.amount;
    return round2(sum);
}

inline double refundedSoFar(const Booking& b) {
    double sum = 0;
    for (const auto& p : b.payments)
        if (p.isRefund) sum += p.amount;
    return round2(sum);
}

// A cancelled booking owes nothing.
inline double balanceOf(const Booking& b) {
    return b.status == BookingStatus::Cancelled ? 0.0 : round2(totalOf(b) - netPaid(b));
}

inline double refundOutstanding(const Booking& b) { return round2(b.refundDueBdt - refundedSoFar(b)); }

// Two overlapping periods share at least one day.
inline bool overlaps(Day from1, Day to1, Day from2, Day to2) { return from1 <= to2 && from2 <= to1; }

// How many seats, rooms or guides are still free over a period.
inline int freeUnits(const std::vector<Slot>& slots, int capacity, Day from, Day to) {
    int used = 0;
    for (const Slot& s : slots)
        if (overlaps(s.from, s.to, from, to)) used += s.qty;
    return capacity - used;
}

// ===========================================================================
// Document checklists
// ===========================================================================
inline std::vector<std::string> missingDocNames(const Registration& r) {
    std::vector<std::string> out;
    for (const auto& d : r.docs)
        if (!d.received) out.push_back(d.name);
    return out;
}

inline std::vector<DocItem> toDocs(const std::vector<std::string>& names) {
    std::vector<DocItem> out;
    for (const auto& n : names) out.push_back({n, false, false});
    return out;
}

inline std::string daysLeftText(Day deadline) {
    const Day left = deadline - today();
    if (left >= 0) return std::to_string(left) + " day(s) left";
    return "passed " + std::to_string(-left) + " day(s) ago";
}

inline std::string documentAlertText(const Registration& r) {
    return "Registration #" + std::to_string(r.id) + " (" + CATEGORY_NAMES[int(r.category)] + " - " + r.programme
         + "): missing " + join(missingDocNames(r)) + ". Deadline " + formatDay(r.deadline)
         + " (" + daysLeftText(r.deadline) + ").";
}

inline std::vector<std::string> pilgrimDocuments() {
    return {"Valid passport", "Medical certificate", "Meningitis vaccination certificate", "Passport photographs"};
}

}  // namespace tams
