# Tour Agency Management System (TAMS)

A console application written in C++17 with no third-party libraries. It implements
the functional requirements in the TAMS Software Requirement Specification.

## Build and run

```bash
make            # builds ./tams
./tams          # starts the program
make clean      # removes build files
```

Requirements: a C++17 compiler (g++ 9+ or clang++ 10+). On Windows use MinGW-w64 or
MSYS2, or build with `g++ -std=c++17 -Iinclude src/*.cpp -o tams.exe`.

## Demo accounts

| Role           | Username     | Password     |
|----------------|--------------|--------------|
| Administrator  | `admin`      | `Admin@123`  |
| Travel Planner | `staff`      | `Staff@123`  |
| Accountant     | `accountant` | `Acc@1234`   |
| Local Guide    | `guide`      | `Guide@123`  |

Customers register from the welcome menu. Promo codes `WELCOME10` and `FESTIVE15` are available.

## Project layout

```
include/
  Common.h          text, console input, dates, on-screen documents
  Security.h        PBKDF2-HMAC-SHA256 hashing, passport encryption, masked input
  Models.h          enums, business rules, data records, money calculations
  TamsApp.h         application class: state and all feature methods
src/
  main.cpp          entry point
  App.cpp           main loop, role menus, permissions, currency display
  Accounts.cpp      registration, login with lockout, profile, passport
  Planning.cpp      destinations, budget packages, tour plans, costing, logistics
  Bookings.cpp      bookings, payments, changes, cancellations, refunds, invoices, feedback
  International.cpp international tours, study abroad, Hajj/Umrah, visa and document tracking
  Admin.cpp         catalogue, promo codes, exchange rates, reports, audit log
  Seed.cpp          demonstration data
  Common.cpp, Security.cpp
```

## Features

| Area | Where |
|------|-------|
| Accounts and roles | Accounts.cpp |
| Destinations and budget packages | Planning.cpp, Admin.cpp |
| Tour plans and costing | Planning.cpp |
| Logistics and conflicts | Planning.cpp |
| Airport pick-up | Planning.cpp |
| Booking and payment | Bookings.cpp |
| Promotions | Bookings.cpp, Admin.cpp |
| Changes, cancellation, refunds, invoices | Bookings.cpp |
| International tours | International.cpp |
| Study abroad and Hajj/Umrah | International.cpp |
| Visa and document tracking | International.cpp |
| Currencies | App.cpp, Admin.cpp |
| Travel insurance | Bookings.cpp |
| Notifications | Accounts.cpp (in-app) |
| Feedback and ratings | Bookings.cpp |
| Reports | Admin.cpp |

## Security and quality notes

- Passwords are stored as salted PBKDF2-HMAC-SHA256 hashes (100,000 iterations).
- Passport numbers are encrypted (HMAC-SHA256 counter mode with encrypt-then-MAC) and shown masked.
- Login locks an account for 5 minutes after 5 failed attempts.
- Cost calculations use one function, so screens, itineraries, invoices and reports agree.
- Critical actions (logins, payments, cancellations, refunds, price and rate changes) are recorded in the audit log, shown on screen under Audit log.

## Simulated services

- **Payment gateway**: the gateway step is simulated. Payments are recorded in full with receipts.
- **Email and SMS**: notifications are stored in the app and shown under Notifications. Connect an SMTP or SMS provider at `Accounts.cpp:showNotices` for production use.
- **Data**: all data is held in memory and reset when the program stops.
- **Prices**: prices vary with the travel date (peak and monsoon seasons, weekend and last-minute departures) and with group size. Live exchange rates and the clock update on every menu.
- **Navigation**: every screen returns to its menu with 0 or ENTER. Documents (itineraries, confirmations, invoices, receipts) are shown on screen. Nothing is written to disk: the AI assistant learns from helpful answers in memory for the current session.

## Known limitations

- Custom tour plans cannot change date. Cancel the booking and book the new dates.
- The data store is in memory. A production deployment needs a relational database.

## AI assistant

The AI features use a local **llama.cpp** server (`llama-server`) on port 8080.

1. Start the server, for example:
   `llama-server -m models/qwen2.5-0.5b-instruct-q4_k_m.gguf --port 8080`
2. Run TAMS. Customers can use:
   - **AI-Driven Smart Tour Plan**: choose destination, days, persons, budget, bus, hotel and service level.
     The program calculates the costs from the catalogue. The model writes the itinerary around those figures.
   - **AI travel assistant**: a chat. Ask about destinations, seasons, tours and booking rules.
     Type `good` to save the last answer, and `done` to finish the chat.

**Learning:** type `good` after an answer you like. Helpful answers are saved in
memory (current session) and reused only for near-identical questions. The model's weights do not change.
The file uses chat-message JSON lines, so it can also serve as fine-tuning data later.
