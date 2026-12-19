// TamsApp.h - the application object. Its methods are implemented in several
// source files, one per functional area:
//   App.cpp            menus, role dashboards, permissions, money display
//   Accounts.cpp       registration, login, profile and passport
//   Planning.cpp       destinations, tour plans, costing, logistics
//   Bookings.cpp       bookings, payments, changes, refunds, invoices, feedback
//   International.cpp  international tours, study abroad, Hajj/Umrah, visas
//   Admin.cpp          catalogue, promotions, rates, reports and audit log
//   Seed.cpp           demonstration data
#pragma once

#include <map>
#include <string>
#include <utility>
#include <vector>

#include "AiMemory.h"
#include "Common.h"
#include "Models.h"

namespace tams {

// Returns the record with this id, or nullptr if it does not exist.
template <class T>
T* lookup(std::map<int, T>& items, int id) {
    const auto it = items.find(id);
    return it == items.end() ? nullptr : &it->second;
}

class TamsApp {
public:
    TamsApp();
    void run();

private:
    // -----------------------------------------------------------------------
    // Application state. All changes are synchronous, so seats, balances and
    // statuses stay consistent after every action.
    // -----------------------------------------------------------------------
    std::map<int, User> users;
    std::map<int, Destination> destinations;
    std::map<int, BudgetPackage> budgetPackages;
    std::map<int, Transport> transports;
    std::map<int, Hotel> hotels;
    std::map<int, Guide> guides;
    std::map<int, Plan> plans;
    std::map<int, Tour> tours;
    std::map<int, Booking> bookings;
    std::map<int, Feedback> feedbacks;
    std::map<int, Registration> registrations;
    std::map<int, StudyProgramme> programmes;
    std::map<int, PilgrimPackage> pilgrimPackages;
    std::map<std::string, Promo> promos;
    std::map<std::string, double> rates;      // units of each currency per 1 BDT
    std::vector<std::string> auditEntries;    // audit trail, kept in memory and shown on screen
    std::vector<Notice> notices;
    AiMemory aiMemory;                              // answers the user found helpful (kept in memory)
    int nextId = 1;
    int nextTransaction = 1000;
    int currentUserId = 0;                    // 0 = nobody is logged in

    // Stores a new record, assigns it the next free id and returns that id.
    template <class T>
    int store(std::map<int, T>& items, T item) {
        item.id = nextId++;
        const int id = item.id;
        items[id] = std::move(item);
        return id;
    }

    // -----------------------------------------------------------------------
    // App.cpp - menus, roles and shared helpers
    // -----------------------------------------------------------------------
    bool runMenu(const std::string& title, const std::vector<MenuItem>& items, const std::string& exitLabel);
    std::vector<MenuItem> guestItems();
    std::vector<MenuItem> roleItems();
    std::vector<MenuItem> customerItems();
    std::vector<MenuItem> staffItems();
    std::vector<MenuItem> accountantItems();
    std::vector<MenuItem> guideItems();
    std::vector<MenuItem> adminItems();

    User& me();
    bool allowed(Permission p);
    static bool hasPermission(Role role, Permission p);
    void notify(int userId, const std::string& text);
    std::string fullNameOf(int userId);
    std::string activeCurrency();
    double liveRate(const std::string& code);          // BDT per unit, with the live movement
    std::string liveRatesText();                        // live rates for the menu header
    std::string moneyIn(double bdt, const std::string& code);
    std::string money(double bdt);
    std::string moneyFor(int userId, double bdt);
    std::string dual(double bdt, int userId);
    std::string destinationName(int id);

    // -----------------------------------------------------------------------
    // Accounts.cpp -
    // -----------------------------------------------------------------------
    bool usernameTaken(const std::string& name);
    User* findUserByName(const std::string& name);
    bool passportInUse(const std::string& passport, int ownerId);
    std::string askPassport(bool optional, int ownerId);
    std::string askNewPassword();
    int createAccount(Role role);
    void createStaffAccount();
    void login();
    void logout();
    void profileMenu();
    void showProfile();
    void printTravelHistory();
    void updateName();
    void updatePhone();
    bool confirmPassword();
    void setPassport();
    void removePassport();
    void changePassword();
    void chooseCurrency();
    void showNotices();

    // -----------------------------------------------------------------------
    // Seed.cpp - demonstration data
    // -----------------------------------------------------------------------
    void seed();
    int addAccount(const std::string& username, const std::string& password,
                   const std::string& fullName, Role role);
    int seedDestination(const std::string& name, const std::string& description, const std::string& seasons);
    void seedBudgetPackages(int destId);
    void seedTransport(int destId, const std::string& type, const std::string& category,
                       const std::string& name, int capacity, double price);
    void seedHotel(int destId, const std::string& category, const std::string& name, int rooms, double rate);
    int seedGuide(int destId, const std::string& name, const std::string& languages);

    // -----------------------------------------------------------------------
    // Planning.cpp - tour planning, costing and logistics
    // -----------------------------------------------------------------------
    Cost calculateCost(const Plan& p);
    void printCost(const Plan& p);
    int cheapestTransport(int destId);
    int cheapestHotel(int destId);
    int packageFor(int destId, int tier);
    int pickDestination(bool includeInactive = false);
    int pickPackage(int destId, bool activeOnly);
    int pickTransport(const Plan& p);
    int pickHotel(const Plan& p);
    void generateAiTourPlan();
    void askAiAssistant();
    std::vector<std::string> transportCategories(int destId);
    std::vector<std::string> hotelCategories(int destId);
    int cheapestTransportIn(int destId, const std::string& category);
    int cheapestHotelIn(int destId, const std::string& category);
    std::string relevantFacts(const std::string& question);
    bool askHelpful();
    int pickGuide(const Plan& p);
    int askCustomerOwner();
    void addNewTransport(int destId);
    void addNewHotel(int destId);
    void addNewGuide(int destId);
    void blockGuideDates(int destId);
    Plan* pickOpenPlan();
    void browseDestinations();
    void showOptions();
    void createPlan();
    void customisePlan();
    void confirmTour(Plan& p);
    void showItinerary(const Plan& p, const std::string& bookingCode);
    void checkAvailability();
    void detectConflicts();
    int countConflicts(const std::string& label, int capacity, const std::vector<Slot>& slots);
    void manageLogistics();
    void viewAssignments();

    // -----------------------------------------------------------------------
    // Bookings.cpp -
    // -----------------------------------------------------------------------
    void bookTour(bool internationalOnly);
    bool hasOpenDeparture(const Tour& t);
    std::string promoProblem(const std::string& code);
    void chooseTourOptions(const Tour& tour, Booking& b);
    void askInsuranceAndPromo(Booking& b);
    void printSummary(const Booking& b);
    void finishBooking(const Booking& draft);
    void bookPlan(Plan& p);
    std::string confirmationText(const Booking& b);
    void myBookings();
    Booking* pickBooking(bool onlyMine);
    std::string bookingSummary(const Booking& b);
    void listBookings();
    void makePayment(Booking& b);
    double readOnlineAmount(double dueBdt);
    void recordOfflinePayment();
    void recordPayment(Booking& b, double bdt, const std::string& method);
    std::string receiptText(const Booking& b, const Payment& p);
    void changeDeparture(Booking& b);
    void cancelBooking(Booking& b);
    Departure* findDeparture(Tour& t, Day date);
    void releaseReservation(const Booking& b);
    void processRefunds();
    void invoiceForBooking();
    void generateInvoice(const Booking& b);
    bool isCompleted(const Booking& b);
    void leaveFeedback();

    // -----------------------------------------------------------------------
    // International.cpp -
    // -----------------------------------------------------------------------
    void internationalMenu();
    void adminInternationalMenu();
    bool requirePassport();
    bool alreadyRegistered(RegCategory category, int refId);
    void addInternationalTour();
    void addDeparture();
    void addTourOption();
    void addProgramme();
    void addPilgrimPackage();
    void applyStudyAbroad();
    void registerPilgrim();
    void myRegistrations();
    void printRegistration(const Registration& r);
    void checkDocumentAlerts();
    void processRegistrations();
    void verifyDocuments(Registration& r);
    void setApplicationStatus(Registration& r);
    void setVisaStatus(Registration& r);
    void sendMissingReminder(Registration& r);

    // -----------------------------------------------------------------------
    // Admin.cpp -
    // -----------------------------------------------------------------------
    void audit(const std::string& action);
    void adminCatalogueMenu();
    void adminFinanceMenu();
    void addDestination();
    void updateDestination();
    void toggleDestination();
    void addBudgetPackage();
    void updatePackagePrices();
    void togglePackage();
    void createPromo();
    void updateExchangeRate();
    void showAuditLog();
    void showReports();
};

}  // namespace tams
