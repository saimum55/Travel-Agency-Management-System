// Seed.cpp - demonstration data so the system can be tried immediately.
// Prices are in BDT. The administrator console's USD prices were converted at 110 BDT per USD.
#include "TamsApp.h"
#include "Security.h"

using namespace std;

namespace tams {

void TamsApp::seed() {
    // units of each currency per 1 BDT. BDT is the base currency.
    rates = {{"BDT", 1.0}, {"USD", 1.0 / 110.0}, {"EUR", 0.92 / 110.0}, {"GBP", 0.79 / 110.0}, {"SAR", 3.75 / 110.0}};

    // ----- accounts -----
    addAccount("admin", "Admin@123", "System Administrator", Role::Admin);
    addAccount("staff", "Staff@123", "Travel Planner", Role::Staff);
    addAccount("accountant", "Acc@1234", "Finance Officer", Role::Accountant);

    // ----- domestic destinations with logistics -----
    const int coxs = seedDestination("Cox's Bazar", "Longest sea beach with seafood, sunsets and Marine Drive.",
                                     "October to March");
    seedBudgetPackages(coxs);
    seedTransport(coxs, "Bus", "Non-AC", "Sohag Paribahan Non-AC", 45, 1200);
    seedTransport(coxs, "Bus", "AC", "Hanif Express AC", 40, 2160);
    seedTransport(coxs, "Bus", "Business Class", "Saintmartin Business Class", 30, 3360);
    seedTransport(coxs, "Bus", "Sleeper", "Green Line Sleeper", 24, 4200);
    seedTransport(coxs, "Train", "Shovan Chair", "Cox's Bazar Express (Shovan)", 120, 960);
    seedTransport(coxs, "Train", "AC Seat", "Cox's Bazar Express (AC Seat)", 80, 2400);
    seedTransport(coxs, "Train", "AC Cabin", "Cox's Bazar Express (AC Cabin)", 30, 3840);
    seedTransport(coxs, "Plane", "Economy", "Biman Dhaka-Cox's Bazar Economy", 120, 7500);
    seedTransport(coxs, "Plane", "Business", "Biman Dhaka-Cox's Bazar Business", 24, 13500);
    seedHotel(coxs, "Budget", "Sea View Guest House", 20, 1800);
    seedHotel(coxs, "3-Star", "Hotel Sea Gull", 30, 3650);
    seedHotel(coxs, "4-Star", "Sayeman Beach Resort", 40, 5950);
    seedHotel(coxs, "5-Star", "Royal Tulip Sea Pearl", 50, 9600);
    seedHotel(coxs, "Resort", "Long Beach Resort & Spa", 25, 11900);
    seedHotel(coxs, "Budget", "Hotel Beach Way", 25, 2150);
    seedHotel(coxs, "3-Star", "Hotel The Cox Today", 30, 4300);
    seedHotel(coxs, "4-Star", "Ocean Paradise Hotel", 35, 6600);
    seedHotel(coxs, "5-Star", "Seagull Premium Suites", 20, 10800);
    const int rahim = seedGuide(coxs, "Rahim Uddin", "English, Bangla");
    seedGuide(coxs, "Selina Akter", "English, Bangla, Hindi");

    // The guide login is linked to the guide record, so assignments can be shown.
    const int guideAccount = addAccount("guide", "Guide@123", "Rahim Uddin", Role::Guide);
    users[guideAccount].guideId = rahim;

    const int sylhet = seedDestination("Sylhet", "Tea gardens, rolling hills and the Ratargul swamp forest.",
                                       "October to April");
    seedBudgetPackages(sylhet);
    seedTransport(sylhet, "Bus", "Non-AC", "Shyamoli Non-AC", 45, 960);
    seedTransport(sylhet, "Bus", "AC", "Green Line AC", 40, 1920);
    seedTransport(sylhet, "Bus", "Business Class", "Hanif Business Class", 30, 2880);
    seedTransport(sylhet, "Bus", "Sleeper", "Ena Sleeper", 24, 3600);
    seedTransport(sylhet, "Train", "Shovan Chair", "Parabat Express (Shovan)", 120, 720);
    seedTransport(sylhet, "Train", "AC Seat", "Parabat Express (AC Seat)", 80, 1800);
    seedTransport(sylhet, "Train", "AC Cabin", "Parabat Express (AC Cabin)", 30, 3000);
    seedTransport(sylhet, "Plane", "Economy", "US-Bangla Dhaka-Sylhet Economy", 72, 5500);
    seedTransport(sylhet, "Plane", "Business", "US-Bangla Dhaka-Sylhet Business", 12, 10000);
    seedHotel(sylhet, "Budget", "Hotel Nirvana Inn", 20, 1600);
    seedHotel(sylhet, "3-Star", "Hotel Rangmahal", 25, 3300);
    seedHotel(sylhet, "4-Star", "Grand Sylhet Hotel", 30, 5600);
    seedHotel(sylhet, "5-Star", "Rose View Hotel", 35, 7800);
    seedHotel(sylhet, "Resort", "Tea Valley Resort", 20, 5400);
    seedHotel(sylhet, "Budget", "Hotel Star Pacific", 20, 1800);
    seedHotel(sylhet, "3-Star", "Hotel Surma", 25, 3300);
    seedHotel(sylhet, "4-Star", "Noorjahan Grand Hotel", 30, 5300);
    seedHotel(sylhet, "Resort", "Nazimgarh Garden Resort", 15, 6500);
    seedGuide(sylhet, "Nusrat Jahan", "English, Hindi");
    seedGuide(sylhet, "Tanvir Ahmed", "English, Bangla");

    const int bandarban = seedDestination("Bandarban", "Hill tracts with waterfalls, tribal villages and trekking.",
                                          "November to February");
    seedBudgetPackages(bandarban);
    seedTransport(bandarban, "Bus", "Non-AC", "Local Non-AC Bus", 45, 1080);
    seedTransport(bandarban, "Bus", "AC", "Hanif Express AC", 40, 2040);
    seedTransport(bandarban, "Bus", "Sleeper", "Shyamoli Sleeper", 24, 3840);
    seedTransport(bandarban, "Jeep", "Chander Gari (Open Jeep)", "Hill Jeep Convoy", 12, 2500);
    seedTransport(bandarban, "Jeep", "Private Jeep (AC)", "Hill Private AC Jeep", 6, 4500);
    seedHotel(bandarban, "Budget", "Hill View Inn", 15, 1450);
    seedHotel(bandarban, "3-Star", "Hotel Hill Palace", 20, 2950);
    seedHotel(bandarban, "4-Star", "Hillside Lodge", 20, 4950);
    seedHotel(bandarban, "Resort", "Nilgiri Cloud Resort", 12, 7550);
    seedHotel(bandarban, "Budget", "Hotel Hilltop Lodge", 12, 1450);
    seedHotel(bandarban, "3-Star", "Hotel Green Valley", 18, 2950);
    seedHotel(bandarban, "4-Star", "Sylvan Cottage Resort", 15, 4950);
    seedHotel(bandarban, "Resort", "Sangu Riverside Resort", 10, 5950);
    seedGuide(bandarban, "Karim Ahmed", "Bangla, English");
    seedGuide(bandarban, "Mong Ching", "Bangla, English");

    const int sundarbans = seedDestination("Sundarbans", "Largest mangrove forest, river cruises and wildlife.",
                                           "November to February");
    seedBudgetPackages(sundarbans);
    seedTransport(sundarbans, "Bus", "Non-AC", "Khulna Non-AC", 45, 1080);
    seedTransport(sundarbans, "Bus", "AC", "Sohag AC", 40, 2040);
    seedTransport(sundarbans, "Bus", "Business Class", "Hanif Business Class", 30, 3120);
    seedTransport(sundarbans, "Train", "AC Seat", "Sundarban Express (AC Seat)", 80, 2160);
    seedTransport(sundarbans, "Train", "AC Cabin", "Sundarban Express (AC Cabin)", 30, 3360);
    seedTransport(sundarbans, "Plane", "Economy", "Novoair Dhaka-Jessore Economy", 70, 5000);
    seedTransport(sundarbans, "Plane", "Business", "Novoair Dhaka-Jessore Business", 10, 9000);
    seedTransport(sundarbans, "Ship", "Cruise Cabin", "Sundarban River Cruise", 30, 5000);
    seedHotel(sundarbans, "Budget", "Hotel River Side", 15, 1450);
    seedHotel(sundarbans, "3-Star", "Hotel Royal Khulna", 20, 2650);
    seedHotel(sundarbans, "4-Star", "Hotel Castle Salam", 25, 4600);
    seedHotel(sundarbans, "Resort", "Mangrove Eco Resort", 15, 5950);
    seedHotel(sundarbans, "Budget", "Hotel Green Park", 15, 1450);
    seedHotel(sundarbans, "3-Star", "Hotel Jessore Palace", 20, 2950);
    seedHotel(sundarbans, "4-Star", "Hotel Royal International", 20, 4600);
    seedHotel(sundarbans, "5-Star", "Sundarban Luxury Houseboat", 10, 9000);
    seedGuide(sundarbans, "Abdul Mannan", "Bangla, English");
    seedGuide(sundarbans, "Farhana Islam", "Bangla, English");

    // ----- fixed-departure domestic tours -----
    Tour coxsTour;
    coxsTour.name = "Cox's Bazar Weekend";
    coxsTour.destination = "Cox's Bazar";
    coxsTour.country = "Bangladesh";
    coxsTour.days = 3;
    coxsTour.pricePerPerson = 12500;
    coxsTour.departures = {{daysFromCivil(2027, 1, 15), 20}, {daysFromCivil(2027, 2, 12), 20}};
    store(tours, coxsTour);

    Tour sylhetTour;
    sylhetTour.name = "Sylhet Tea Garden Tour";
    sylhetTour.destination = "Sylhet";
    sylhetTour.country = "Bangladesh";
    sylhetTour.days = 4;
    sylhetTour.pricePerPerson = 15000;
    sylhetTour.departures = {{daysFromCivil(2027, 2, 5), 12}, {daysFromCivil(2027, 3, 5), 12}};
    store(tours, sylhetTour);

    // ----- international tours with visa information, documents and optional upgrades -----
    Tour dubai;
    dubai.name = "Dubai City Break";
    dubai.destination = "Dubai";
    dubai.country = "UAE";
    dubai.days = 5;
    dubai.pricePerPerson = 98000;
    dubai.international = true;
    dubai.visaInfo = "Check the official UAE visa portal for current requirements before travel.";
    dubai.requiredDocs = {"Valid passport", "Visa application form", "Passport photographs", "Flight itinerary"};
    dubai.hotelOptions = {{"Budget city hotel", 4500}, {"4-star hotel near the Marina", 8500}};   // per night
    dubai.transportOptions = {{"Shared airport transfer", 1800}, {"Private car with driver", 4500}};
    dubai.departures = {{daysFromCivil(2027, 4, 10), 15}, {daysFromCivil(2027, 6, 5), 15}};
    store(tours, dubai);

    Tour kuala;
    kuala.name = "Kuala Lumpur Holiday";
    kuala.destination = "Kuala Lumpur";
    kuala.country = "Malaysia";
    kuala.days = 6;
    kuala.pricePerPerson = 75000;
    kuala.international = true;
    kuala.visaInfo = "Apply for the Malaysian eVisa on the official portal before travel.";
    kuala.requiredDocs = {"Valid passport", "Visa application form", "Passport photographs", "Flight itinerary"};
    kuala.departures = {{daysFromCivil(2027, 5, 20), 12}};
    store(tours, kuala);

    // ----- promotions -----
    promos["WELCOME10"] = Promo{"WELCOME10", 10, daysFromCivil(2030, 12, 31)};
    promos["FESTIVE15"] = Promo{"FESTIVE15", 15, daysFromCivil(2027, 6, 30)};

    // ----- study-abroad programmes -----
    StudyProgramme msc;
    msc.name = "MSc Computer Science";
    msc.institution = "University of Malaya";
    msc.country = "Malaysia";
    msc.tuitionBdt = 660000;
    msc.deadline = daysFromCivil(2027, 3, 31);
    msc.requiredDocs = {"Valid passport", "Academic transcripts", "English test score",
                        "Statement of purpose", "Passport photographs"};
    store(programmes, msc);

    StudyProgramme mba;
    mba.name = "MBA";
    mba.institution = "Coventry University";
    mba.country = "United Kingdom";
    mba.tuitionBdt = 1320000;
    mba.deadline = daysFromCivil(2027, 5, 31);
    mba.requiredDocs = msc.requiredDocs;
    store(programmes, mba);

    // ----- Hajj and Umrah packages -----
    PilgrimPackage umrah;
    umrah.type = RegCategory::Umrah;
    umrah.name = "Umrah Standard (14 days)";
    umrah.accommodation = "Hotels near the Haram, Makkah";
    umrah.transportSchedule = "Daily bus transfers Makkah-Madinah";
    umrah.priceBdt = 175000;
    umrah.days = 14;
    umrah.groupCapacity = 40;
    umrah.departure = daysFromCivil(2027, 1, 10);
    umrah.requiredDocs = pilgrimDocuments();
    store(pilgrimPackages, umrah);

    PilgrimPackage hajj;
    hajj.type = RegCategory::Hajj;
    hajj.name = "Hajj Standard (21 days)";
    hajj.accommodation = "Mina camps and Makkah hotels";
    hajj.transportSchedule = "Scheduled coach transfers per Hajj plan";
    hajj.priceBdt = 550000;
    hajj.days = 21;
    hajj.groupCapacity = 40;
    hajj.departure = daysFromCivil(2027, 5, 20);
    hajj.requiredDocs = pilgrimDocuments();
    store(pilgrimPackages, hajj);
}

// ===========================================================================
// Seeding helpers
// ===========================================================================

int TamsApp::addAccount(const string& username, const string& password, const string& fullName, Role role) {
    User u;
    u.id = nextId++;
    u.username = username;
    u.salt = newSalt();
    u.passwordHash = hashPassword(u.salt, password);
    u.fullName = fullName;
    u.role = role;
    users[u.id] = u;
    return u.id;
}

int TamsApp::seedDestination(const string& name, const string& description, const string& seasons) {
    Destination d;
    d.name = name;
    d.description = description;
    d.seasons = seasons;
    return store(destinations, d);
}

// Three budget packages (Economy, Standard, Premium) for every destination.
void TamsApp::seedBudgetPackages(int destId) {
    const string names[3] = {"Economy Essentials", "Standard Comfort", "Premium Experience"};
    const double guide[3] = {1500, 2500, 4000};     // BDT per day
    const double meals[3] = {900, 1500, 2400};      // BDT per person per day
    const double other[3] = {1000, 1800, 2800};     // BDT per person
    for (int tier = 0; tier < 3; ++tier) {
        BudgetPackage pk;
        pk.destId = destId;
        pk.tier = tier;
        pk.name = names[tier];
        pk.guidePerDay = guide[tier];
        pk.mealsPerDay = meals[tier];
        pk.otherPerPerson = other[tier];
        store(budgetPackages, pk);
    }
}

void TamsApp::seedTransport(int destId, const string& type, const string& category, const string& name,
                            int capacity, double price) {
    Transport t;
    t.destId = destId;
    t.type = type;
    t.category = category;
    t.name = name;
    t.capacity = capacity;
    t.pricePerPerson = price;
    store(transports, t);
}

void TamsApp::seedHotel(int destId, const string& category, const string& name, int rooms, double rate) {
    Hotel h;
    h.destId = destId;
    h.category = category;
    h.name = name;
    h.rooms = rooms;
    h.ratePerNight = rate;
    store(hotels, h);
}

int TamsApp::seedGuide(int destId, const string& name, const string& languages) {
    Guide g;
    g.destId = destId;
    g.name = name;
    g.languages = languages;
    return store(guides, g);
}

}  // namespace tams
