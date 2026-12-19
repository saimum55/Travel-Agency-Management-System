// Bookings.cpp - booking, payment and the customer's booking lifecycle
//. Both fixed-departure tours and custom plans
// become bookings, so payments, invoices and refunds work the same way for both.
#include "TamsApp.h"

#include <algorithm>
#include <iostream>
#include <sstream>

using namespace std;

namespace tams {

namespace {
string bookingCode(int id) { return "TAMS-" + to_string(id); }
}  // namespace

// ===========================================================================
// Fixed-departure tours
// ===========================================================================

bool TamsApp::hasOpenDeparture(const Tour& t) {
    for (const auto& d : t.departures)
        if (d.date >= today() && d.seatsLeft > 0) return true;
    return false;
}

// a promo code must exist, not be expired, and not already be used by this customer.
string TamsApp::promoProblem(const string& code) {
    const auto it = promos.find(code);
    if (it == promos.end()) return "Promo code not recognised.";
    if (it->second.expiry < today()) return "This promo code has expired.";
    for (const auto& entry : bookings) {
        const Booking& b = entry.second;
        if (b.userId == currentUserId && b.promoCode == code && b.status != BookingStatus::Cancelled)
            return "You have already used this promo code.";
    }
    return "";
}

// books one departure of a tour. Seats are reserved only after the customer confirms.
void TamsApp::bookTour(bool internationalOnly) {
    if (!allowed(Permission::BookTour)) return;

    vector<int> shown;
    for (const auto& entry : tours) {
        const Tour& t = entry.second;
        if (internationalOnly && !t.international) continue;
        if (!hasOpenDeparture(t)) continue;
        shown.push_back(t.id);
        cout << "  " << shown.size() << ". " << t.name << " (" << t.destination << ", " << t.days << " days) - "
             << money(t.pricePerPerson) << " per person" << (t.international ? " [international]" : "") << '\n';
        if (t.international)
            cout << "       Visa: " << t.visaInfo << "\n       Documents: " << join(t.requiredDocs) << '\n';
    }
    if (shown.empty()) {
        cout << "  No tours are available to book right now.\n";
        return;
    }
    Tour& tour = tours.at(shown[readChoice("  Choose tour", 1, int(shown.size())) - 1]);

    // with international travel needs a passport number on the profile.
    if (tour.international && me().passport.empty()) {
        cout << "  International tours need a passport number. Add it under My profile first.\n";
        return;
    }

    vector<Departure*> open;
    for (auto& d : tour.departures)
        if (d.date >= today() && d.seatsLeft > 0) open.push_back(&d);
    for (size_t i = 0; i < open.size(); ++i)
        cout << "  " << i + 1 << ". " << formatDay(open[i]->date) << " (" << open[i]->seatsLeft << " seats left)\n";
    Departure& dep = *open[readChoice("  Choose departure", 1, int(open.size())) - 1];

    Booking b;
    b.kind = BookingKind::FixedTour;
    b.userId = currentUserId;
    b.tourId = tour.id;
    b.title = tour.name;
    b.destination = tour.destination + ", " + tour.country;
    b.days = tour.days;
    b.departure = dep.date;
    b.bookedOn = today();
    const int maxTravellers = min(dep.seatsLeft, MAX_TRAVELLERS);
    b.travellers = readInt("  Number of travellers (1-" + to_string(maxTravellers) + "): ", 1, maxTravellers);

    chooseTourOptions(tour, b);
    askInsuranceAndPromo(b);
    printSummary(b);
    if (!yesNo("  Confirm booking?")) {
        cout << "  Booking not saved. No seats were reserved.\n";
        return;
    }

    // Save seats, booking and international travel record together.
    dep.seatsLeft -= b.travellers;
    b.id = nextId++;
    b.code = bookingCode(b.id);
    if (tour.international) {
        Registration r;
        r.userId = currentUserId;
        r.category = RegCategory::InternationalTour;
        r.refId = tour.id;
        r.bookingId = b.id;
        r.programme = tour.name;
        r.country = tour.country;
        r.passport = me().passport;
        r.deadline = dep.date - TRAVEL_DOCUMENT_LEAD_DAYS;
        r.applicationStatus = "Booked";
        r.visaStatus = VISA_STATUSES[0];
        r.docs = toDocs(tour.requiredDocs);
        b.registrationId = store(registrations, r);
    }
    finishBooking(b);
}

// Optional upgrades for international tours (set by the administrator).
// Price is per person (per night for hotels) and is locked into the booking subtotal.
void TamsApp::chooseTourOptions(const Tour& tour, Booking& b) {
    double extraPerPerson = 0;
    vector<string> chosen;

    if (!tour.hotelOptions.empty()) {
        cout << "  Hotel upgrade (price per person per night):\n    0. Standard hotel included\n";
        for (size_t i = 0; i < tour.hotelOptions.size(); ++i)
            cout << "    " << i + 1 << ". " << tour.hotelOptions[i].name << " - "
                 << money(tour.hotelOptions[i].price) << " per night\n";
        const int c = readInt("  Choose hotel: ", 0, int(tour.hotelOptions.size()));
        if (c > 0) {
            extraPerPerson += tour.hotelOptions[c - 1].price * (tour.days - 1);
            chosen.push_back(tour.hotelOptions[c - 1].name);
        }
    }
    if (!tour.transportOptions.empty()) {
        cout << "  Transfer upgrade (price per person):\n    0. Standard transport included\n";
        for (size_t i = 0; i < tour.transportOptions.size(); ++i)
            cout << "    " << i + 1 << ". " << tour.transportOptions[i].name << " - "
                 << money(tour.transportOptions[i].price) << " per person\n";
        const int c = readInt("  Choose transfer: ", 0, int(tour.transportOptions.size()));
        if (c > 0) {
            extraPerPerson += tour.transportOptions[c - 1].price;
            chosen.push_back(tour.transportOptions[c - 1].name);
        }
    }
    b.extras = join(chosen, "; ");
    // Fixed departures also follow the demand for the departure date and the group size.
    const double demand = demandFor(b.departure).combined();
    const double groupRate = groupDiscountRate(b.travellers);
    b.subtotalBdt = round2((tour.pricePerPerson + extraPerPerson) * b.travellers * demand * (1.0 - groupRate));
}

// optional travel insurance and optional promo code.
void TamsApp::askInsuranceAndPromo(Booking& b) {
    if (yesNo("  Add travel insurance (" + money(INSURANCE_PER_TRAVELLER) + " per traveller)?"))
        b.insuranceBdt = round2(INSURANCE_PER_TRAVELLER * b.travellers);

    const string code = toUpper(readLine("  Promo code (Enter to skip): "));
    if (code.empty()) return;
    const string problem = promoProblem(code);
    if (!problem.empty()) {
        cout << "  " << problem << " Continuing without a promo code.\n";
        return;
    }
    b.promoCode = code;
    b.discountBdt = round2(subtotalOf(b) * promos.at(code).percent / 100.0);
    cout << "  Promo " << code << " applied: " << promos.at(code).percent << "% off.\n";
}

void TamsApp::printSummary(const Booking& b) {
    cout << "\n  --- Booking summary ---\n"
         << "  Tour        : " << b.title << " on " << formatDay(b.departure) << " for " << b.travellers
         << " traveller(s)\n"
         << "  Tour price  : " << money(subtotalOf(b)) << '\n';
    if (!b.extras.empty()) cout << "  Upgrades    : " << b.extras << '\n';
    if (b.insuranceBdt > 0) cout << "  Insurance   : " << money(b.insuranceBdt) << '\n';
    if (b.discountBdt > 0) cout << "  Discount    : -" << money(b.discountBdt) << '\n';
    cout << "  TOTAL       : " << money(totalOf(b)) << '\n'
         << "  Deposit (" << int(DEPOSIT_RATE * 100) << "%) to confirm: "
         << money(round2(totalOf(b) * DEPOSIT_RATE)) << '\n';
}

// Stores a finished booking, writes its confirmation, notifies the customer and offers payment.
void TamsApp::finishBooking(const Booking& draft) {
    bookings[draft.id] = draft;
    const Booking& saved = bookings.at(draft.id);
    notify(saved.userId, "Booking " + saved.code + " created. Pay the "
                         + moneyFor(saved.userId, round2(totalOf(saved) * DEPOSIT_RATE)) + " deposit to confirm it.");
    cout << "\n  Booking " << saved.code << " created. Confirmation:\n";
    showDocument(confirmationText(saved));
    cout << "  Pay at least the deposit to confirm your booking.\n";
    if (yesNo("  Pay now?")) makePayment(bookings.at(draft.id));
}

string TamsApp::confirmationText(const Booking& b) {
    ostringstream o;
    o << "BOOKING CONFIRMATION\n"
      << "Booking    : " << b.code << "\n"
      << "Status     : " << BOOKING_STATUS_NAMES[int(b.status)] << "\n"
      << "Tour       : " << b.title << " (" << b.destination << ")\n"
      << "Departure  : " << formatDay(b.departure) << "\n"
      << "Travellers : " << b.travellers << "\n"
      << "Total      : " << dual(totalOf(b), b.userId) << "\n"
      << "Deposit    : " << dual(round2(totalOf(b) * DEPOSIT_RATE), b.userId) << " ("
      << int(DEPOSIT_RATE * 100) << "%) to confirm\n";
    return o.str();
}

// ===========================================================================
// Custom plans become bookings
// ===========================================================================

void TamsApp::bookPlan(Plan& p) {
    const Day from = p.start, to = p.start + p.days - 1;
    const int rooms = (p.travellers + 1) / 2;
    Transport* t = lookup(transports, p.transportId);
    Hotel* h = lookup(hotels, p.hotelId);
    Guide* g = lookup(guides, p.guideId);

    // 1. Check that everything is free on these dates
    if (p.useTransport && (!t || freeUnits(t->slots, t->capacity, from, to) < p.travellers)) {
        cout << "  Sorry, not enough seats on the chosen transport on these dates.\n"
             << "  Choose another transport from 'Customise a tour plan'.\n";
        return;
    }
    if (p.useHotel && (!h || freeUnits(h->slots, h->rooms, from, to) < rooms)) {
        cout << "  Sorry, not enough rooms in the chosen hotel on these dates.\n"
             << "  Choose another hotel from 'Customise a tour plan'.\n";
        return;
    }
    if (p.useGuide && (!g || freeUnits(g->slots, 1, from, to) < 1)) {
        cout << "  Sorry, the chosen guide is not free on these dates.\n"
             << "  Choose another guide from 'Customise a tour plan'.\n";
        return;
    }

    // 2. Build the booking. The price is locked now.
    Booking b;
    b.kind = BookingKind::CustomTour;
    b.userId = p.userId;
    b.planId = p.id;
    b.title = "Custom tour (plan #" + to_string(p.id) + ")";
    b.destination = destinationName(p.destId);
    b.days = p.days;
    b.travellers = p.travellers;
    b.departure = from;
    b.bookedOn = today();
    b.subtotalBdt = round2(calculateCost(p).total());
    b.id = nextId++;
    b.code = bookingCode(b.id);

    askInsuranceAndPromo(b);
    printSummary(b);
    if (!yesNo("  Confirm booking?")) {
        cout << "  Booking not saved. No seats were reserved.\n";
        return;
    }

    // 3. Reserve transport, hotel and guide, each tagged with this booking.
    if (p.useTransport) t->slots.push_back({from, to, p.travellers, b.id});
    if (p.useHotel) h->slots.push_back({from, to, rooms, b.id});
    if (p.useGuide) g->slots.push_back({from, to, 1, b.id});
    p.booked = true;

    finishBooking(b);
    showItinerary(p, b.code);
}

// Releases every reservation made by a booking, such as on cancellation.
void TamsApp::releaseReservation(const Booking& b) {
    auto release = [&b](vector<Slot>& slots) {
        slots.erase(remove_if(slots.begin(), slots.end(), [&b](const Slot& s) { return s.bookingId == b.id; }),
                    slots.end());
    };
    for (auto& e : transports) release(e.second.slots);
    for (auto& e : hotels) release(e.second.slots);
    for (auto& e : guides) release(e.second.slots);
    if (Plan* p = lookup(plans, b.planId)) p->cancelled = true;
}

// ===========================================================================
// Customer booking menu and lists
// ===========================================================================

void TamsApp::myBookings() {
    if (!allowed(Permission::ManageOwnBookings)) return;
    Booking* b = pickBooking(true);
    if (!b) return;
    runMenu("Booking " + b->code, {
        {"Make a payment", [this, b] { makePayment(*b); }},
        {"Change departure date (fixed-departure tours)", [this, b] { changeDeparture(*b); }},
        {"Cancel booking", [this, b] { cancelBooking(*b); }},
        {"View invoice", [this, b] { generateInvoice(*b); }},
    }, "Back");
}

Booking* TamsApp::pickBooking(bool onlyMine) {
    bool any = false;
    for (const auto& entry : bookings) {
        if (onlyMine && entry.second.userId != currentUserId) continue;
        any = true;
        cout << "  #" << entry.second.id << "  " << bookingSummary(entry.second) << '\n';
    }
    if (!any) {
        cout << "  No bookings found.\n";
        return nullptr;
    }
    const int id = readInt("  Booking number: ", 1, 1000000);
    const auto it = bookings.find(id);
    if (it == bookings.end() || (onlyMine && it->second.userId != currentUserId)) {
        cout << "  No booking with that number.\n";
        return nullptr;
    }
    return &it->second;
}

string TamsApp::bookingSummary(const Booking& b) {
    return b.code + " | " + b.title + " | " + formatDay(b.departure) + " | " + BOOKING_STATUS_NAMES[int(b.status)]
         + " | total " + moneyFor(b.userId, totalOf(b)) + " | balance " + moneyFor(b.userId, balanceOf(b));
}

void TamsApp::listBookings() {
    if (!allowed(Permission::ViewAllBookings)) return;
    if (bookings.empty()) {
        cout << "  No bookings yet.\n";
        return;
    }
    for (const auto& entry : bookings) cout << "  #" << entry.second.id << "  " << bookingSummary(entry.second) << '\n';
}

// ===========================================================================
// Payments and receipts
// ===========================================================================

// online payment. The gateway step is simulated; the result is recorded in full.
void TamsApp::makePayment(Booking& b) {
    if (b.status == BookingStatus::Cancelled) {
        cout << "  This booking is cancelled and cannot take payments.\n";
        return;
    }
    const double due = balanceOf(b);
    if (due <= 0.005) {
        cout << "  Nothing is due on this booking.\n";
        return;
    }
    cout << "  Balance due: " << dual(due, b.userId) << "\n  1. Pay in full   2. Pay an instalment\n";
    const bool instalment = readInt("  Select: ", 1, 2) == 2;
    const double bdt = instalment ? readOnlineAmount(due) : due;
    cout << "  Processing with the certified payment gateway... approved (TXN-" << nextTransaction++ << ").\n";
    recordPayment(b, bdt, instalment ? "Online (instalment)" : "Online (full)");
}

// Reads an amount in the customer's currency and converts it to BDT.
double TamsApp::readOnlineAmount(double dueBdt) {
    const string currency = activeCurrency();
    while (true) {
        const double shown = readAmount("  Amount (" + currency + "): ", 0.01);
        const double bdt = round2(shown / liveRate(currency));
        if (bdt <= dueBdt + 0.005) return min(bdt, dueBdt);
        cout << "  The amount is more than the balance due (" << money(dueBdt) << ").\n";
    }
}

// offline recording of cash or bank transfers by the accountant.
void TamsApp::recordOfflinePayment() {
    if (!allowed(Permission::RecordPayments)) return;
    Booking* b = pickBooking(false);
    if (!b) return;
    const double due = balanceOf(*b);
    if (due <= 0.005) {
        cout << "  Nothing is due on this booking.\n";
        return;
    }
    cout << "  Balance due: " << dual(due, b->userId) << "\n  1. Cash   2. Bank transfer\n";
    const string method = readInt("  Select: ", 1, 2) == 1 ? "Offline (cash)" : "Offline (bank transfer)";
    const double bdt = readAmount("  Amount received (BDT): ", 0.01);
    if (bdt > due + 0.005) {
        cout << "  The amount is more than the balance due.\n";
        return;
    }
    recordPayment(*b, bdt, method);
}

// Stores a payment, writes its receipt, confirms the booking once the deposit is paid,
// and writes an audit entry.
void TamsApp::recordPayment(Booking& b, double bdt, const string& method) {
    b.payments.push_back({round2(bdt), method, today(), false});
    const Payment& p = b.payments.back();
    cout << "  Receipt:\n";
    showDocument(receiptText(b, p));
    audit("PAYMENT " + formatAmount(bdt) + " BDT on " + b.code + " (" + method + ")");

    if (b.status == BookingStatus::Pending && netPaid(b) >= round2(DEPOSIT_RATE * totalOf(b)) - 0.005) {
        b.status = BookingStatus::Confirmed;
        notify(b.userId, "Booking " + b.code + " is confirmed.");
        cout << "  Booking " << b.code << " is now CONFIRMED.\n";
    }
    notify(b.userId, "Payment of " + moneyFor(b.userId, bdt) + " received for " + b.code
                     + ". Balance: " + moneyFor(b.userId, balanceOf(b)) + ".");
}

string TamsApp::receiptText(const Booking& b, const Payment& p) {
    ostringstream o;
    o << (p.isRefund ? "REFUND RECEIPT" : "PAYMENT RECEIPT") << "\n"
      << "Booking      : " << b.code << "\n"
      << "Date         : " << formatDay(p.date) << "\n"
      << "Method       : " << p.method << "\n"
      << "Amount       : " << dual(p.amount, b.userId) << "\n"
      << "Paid to date : " << dual(netPaid(b), b.userId) << "\n"
      << "Balance      : " << dual(balanceOf(b), b.userId) << "\n";
    return o.str();
}

// ===========================================================================
// Changes and cancellations
// ===========================================================================

// Changes the departure of a fixed-departure booking to another date with enough seats.
void TamsApp::changeDeparture(Booking& b) {
    if (b.status == BookingStatus::Cancelled) {
        cout << "  A cancelled booking cannot be changed.\n";
        return;
    }
    if (b.kind == BookingKind::CustomTour) {
        cout << "  Custom tours cannot change date. Cancel this booking and book the new dates.\n";
        return;
    }
    if (b.departure - today() < MIN_DAYS_FOR_DATE_CHANGE) {
        cout << "  Departure changes must be requested at least " << MIN_DAYS_FOR_DATE_CHANGE
             << " days before departure.\n";
        return;
    }
    Tour& t = tours.at(b.tourId);
    vector<Departure*> options;
    for (auto& d : t.departures)
        if (d.date != b.departure && d.date >= today() && d.seatsLeft >= b.travellers) options.push_back(&d);
    if (options.empty()) {
        cout << "  No other departure has enough free seats for " << b.travellers << " traveller(s).\n";
        return;
    }
    cout << "  Current departure: " << formatDay(b.departure) << '\n';
    for (size_t i = 0; i < options.size(); ++i)
        cout << "  " << i + 1 << ". " << formatDay(options[i]->date) << " (" << options[i]->seatsLeft
             << " seats left)\n";
    Departure& target = *options[readChoice("  Choose new departure", 1, int(options.size())) - 1];

    // Move the seats in one step: release the old date and reserve the new one.
    for (auto& d : t.departures)
        if (d.date == b.departure) d.seatsLeft += b.travellers;
    target.seatsLeft -= b.travellers;
    b.departure = target.date;
    if (b.registrationId != 0) {
        Registration& r = registrations.at(b.registrationId);
        r.deadline = b.departure - TRAVEL_DOCUMENT_LEAD_DAYS;
        r.lastAlert = -1;
    }
    notify(b.userId, "Booking " + b.code + " now departs " + formatDay(b.departure) + ".");
    cout << "  Departure changed to " << formatDay(b.departure) << ".\n";
}

// cancellation under the refund policy. The refund is queued for the accountant.
void TamsApp::cancelBooking(Booking& b) {
    if (b.status == BookingStatus::Cancelled) {
        cout << "  This booking is already cancelled.\n";
        return;
    }
    const Day daysLeft = b.departure - today();
    const double percent = daysLeft >= 30 ? 0.90 : daysLeft >= 15 ? 0.50 : 0.0;
    const double refund = round2(netPaid(b) * percent);
    cout << "  Policy: 30+ days before departure = 90% refund, 15-29 days = 50%, under 15 days = no refund.\n"
         << "  Refund due: " << dual(refund, b.userId) << '\n';
    if (!yesNo("  Confirm cancellation?")) return;

    if (b.kind == BookingKind::FixedTour) {
        if (Departure* d = findDeparture(tours.at(b.tourId), b.departure)) d->seatsLeft += b.travellers;
    } else {
        releaseReservation(b);
    }
    b.status = BookingStatus::Cancelled;
    b.refundDueBdt = refund;
    if (b.registrationId != 0) registrations.at(b.registrationId).applicationStatus = "Cancelled";
    audit("CANCELLATION " + b.code + " refund due " + formatAmount(refund) + " BDT");
    notify(b.userId, "Booking " + b.code + " was cancelled. Refund due: " + moneyFor(b.userId, refund) + ".");
    cout << "  Booking cancelled. "
         << (refund > 0 ? "The refund will be processed by the accounts team.\n" : "No refund applies.\n");
}

Departure* TamsApp::findDeparture(Tour& t, Day date) {
    for (auto& d : t.departures)
        if (d.date == date) return &d;
    return nullptr;
}

// ===========================================================================
// Refunds and invoices
// ===========================================================================

// Accountant pays refunds that cancellations queued.
void TamsApp::processRefunds() {
    if (!allowed(Permission::ProcessRefunds)) return;
    bool any = false;
    for (const auto& entry : bookings) {
        const Booking& b = entry.second;
        if (b.status != BookingStatus::Cancelled || refundOutstanding(b) <= 0.005) continue;
        any = true;
        cout << "  #" << b.id << "  " << b.code << " | " << fullNameOf(b.userId) << " | refund outstanding "
             << dual(refundOutstanding(b), b.userId) << '\n';
    }
    if (!any) {
        cout << "  No refunds are waiting to be processed.\n";
        return;
    }
    const int id = readInt("  Booking number: ", 1, 1000000);
    const auto it = bookings.find(id);
    if (it == bookings.end() || it->second.status != BookingStatus::Cancelled
        || refundOutstanding(it->second) <= 0.005) {
        cout << "  That booking has no refund waiting.\n";
        return;
    }
    Booking& b = it->second;
    const double amount = refundOutstanding(b);
    if (!yesNo("  Pay the refund of " + dual(amount, b.userId) + " now?")) return;
    b.payments.push_back({amount, "Refund (bank transfer)", today(), true});
    const Payment& p = b.payments.back();
    cout << "  Refund processed. Receipt:\n";
    showDocument(receiptText(b, p));
    audit("REFUND " + formatAmount(amount) + " BDT on " + b.code);
    notify(b.userId, "Refund of " + moneyFor(b.userId, amount) + " for " + b.code + " has been paid.");
}

void TamsApp::invoiceForBooking() {
    if (!allowed(Permission::GenerateInvoices)) return;
    if (Booking* b = pickBooking(false)) generateInvoice(*b);
}

// invoice with itemised amounts, payments and refunds.
void TamsApp::generateInvoice(const Booking& b) {
    ostringstream o;
    o << "INVOICE " << b.code << "\n"
      << "Issued      : " << formatDay(today()) << "\n"
      << "Customer    : " << fullNameOf(b.userId) << "\n"
      << "Tour        : " << b.title << " (" << b.destination << ")\n"
      << "Departure   : " << formatDay(b.departure) << "\n"
      << "Travellers  : " << b.travellers << "\n"
      << "Amounts are in BDT, with the customer's currency in brackets.\n\n";
    auto line = [&](const string& label, double bdt) {
        o << "  " << padRight(label, 22) << padLeft(dual(bdt, b.userId), 40) << '\n';
    };
    line("Tour price", subtotalOf(b));
    if (!b.extras.empty()) o << "  Upgrades: " << b.extras << '\n';
    if (b.insuranceBdt > 0) line("Travel insurance", b.insuranceBdt);
    if (b.discountBdt > 0) line("Promo " + b.promoCode, -b.discountBdt);
    o << "  " << string(62, '-') << '\n';
    line("TOTAL", totalOf(b));
    line("Paid to date", netPaid(b));
    line("Balance due", balanceOf(b));
    if (b.status == BookingStatus::Cancelled) {
        line("Refund due", b.refundDueBdt);
        line("Refunded", refundedSoFar(b));
    }
    cout << '\n';
    showDocument(o.str());
    pressEnterToGoBack();
}

// ===========================================================================
// Feedback after a tour
// ===========================================================================

// A booking is completed when it is confirmed and its last day has passed.
bool TamsApp::isCompleted(const Booking& b) {
    return b.status == BookingStatus::Confirmed && b.departure + b.days - 1 < today();
}

void TamsApp::leaveFeedback() {
    if (!allowed(Permission::ManageOwnBookings)) return;
    vector<Booking*> eligible;
    for (auto& entry : bookings) {
        Booking& b = entry.second;
        if (b.userId != currentUserId || !isCompleted(b)) continue;
        bool reviewed = false;
        for (const auto& f : feedbacks)
            if (f.second.bookingId == b.id) reviewed = true;
        if (!reviewed) eligible.push_back(&b);
    }
    if (eligible.empty()) {
        cout << "  No completed tours are waiting for feedback.\n";
        return;
    }
    for (size_t i = 0; i < eligible.size(); ++i)
        cout << "  " << i + 1 << ". " << eligible[i]->title << " (" << eligible[i]->destination << ", "
             << formatDay(eligible[i]->departure) << ")\n";
    const Booking& chosen = *eligible[readChoice("  Choose tour", 1, int(eligible.size())) - 1];

    Feedback f;
    f.userId = currentUserId;
    f.bookingId = chosen.id;
    f.rating = readInt("  Rating (1 = poor, 5 = excellent): ", 1, 5);
    f.comment = readLine("  Comments (optional): ");
    store(feedbacks, f);
    notify(currentUserId, "Thank you for rating " + chosen.code + ".");
    cout << "  Thank you. Your feedback has been recorded.\n";
}

}  // namespace tams
