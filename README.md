# auction-server

A real-time auction server written in C++ on top of kqueue, with a terminal client and a bot simulator driven by behavior trees.

## 1. Features & Requirements

The project is built against the following requirements.

### Server (AuctionServer)

- [ ] **Login & lobby:** A client connects, logs in with a user ID, and enters the lobby. A user ID that is already connected is rejected.
- [ ] **Auction list:** From the lobby, a client can list ongoing auctions (auction ID, item name, current price, time left, participants).
- [ ] **Create auction:** A client registers an auction with an item name, a starting price, and a duration (30–300 s). The seller automatically joins the auction room.
- [ ] **Join & leave:** Joining an auction by ID returns its current state (current price, highest bidder, time left). Leaving returns the client to the lobby.
- [ ] **Quick join:** On a quick-join request, the client joins the open auction that closes soonest.
- [ ] **Capacity:** An auction room holds at most 50 clients. When it is full, no one else can join.
- [ ] **Bidding & broadcast:** A bid of at least the current price plus the minimum increment (100) becomes the new highest bid, and the new price is broadcast to everyone in the auction room.
- [ ] **Bid validation:** Bids from the seller, repeat bids from the current highest bidder, bids below the minimum increment, and bids on closed auctions are rejected with a reason.
- [ ] **Concurrent bids:** Bids on the same auction are processed one at a time in arrival order, so only one of several simultaneous bids wins.
- [ ] **Closing & award:** When time runs out, the item goes to the highest bidder, or the auction ends unsold if there were no bids. The result is broadcast to the room, and every participant is sent back to the lobby.
- [ ] **Anti-sniping extension:** A bid placed in the last 10 seconds extends the remaining time back to 10 seconds.
- [ ] **Idle timeout:** Sessions that stay silent for 60 seconds are closed. Clients send a heartbeat every 20 seconds.
- [ ] **Bid history:** Every bid and auction result is recorded in an in-memory store (`std::deque`), and records older than 7 days are purged automatically.
- [ ] **(Extension) Balance & deposit:** A user receives 100,000 on first login. Becoming the highest bidder places a hold on the bid amount, and being outbid releases it. On award, the held amount is settled to the seller. Bids above the available balance are rejected.
- [ ] **(Extension) Multithreading:** N I/O threads handle sending and receiving, while a single logic thread runs the auctions, so auction logic needs no locks.

### Clients (AuctionClient / AuctionBotClient)

- [ ] **Manual client (AuctionClient):**
    - A terminal command interface for connecting, listing, creating, joining, leaving, and quick-joining auctions, and for bidding.
- [ ] **Bot client (AuctionBotClient):**
    - N bots connect on separate threads and act at random (create auctions, join, bid, give up, and so on).
- [ ] **Behavior tree:** Bots decide what to do with a probabilistic behavior tree. Each bot picks the maximum price it is willing to pay for each auction and never bids above it.

---

## 2. Bot Behavior Design (Behavior Tree)

`AuctionBotClient` decides and acts on its own according to the behavior tree (BT) below.

- On joining an auction, a bot picks its **maximum willingness to pay** (starting price × a random factor of 1.5–4.0). In the balance extension, this is also capped by the bot's available balance.
- When an auction closes, the server sends every participant back to the lobby (`AuctionClosedNtf`), so bots switch to `InLobby` automatically.

```
(Root - Selector '?')
|
|--- (Sequence '->') : "Connect"
|    |
|    +-- (Condition) : IsState(Disconnected)?
|    +-- (Action)    : TryConnectToServer()
|
|--- (Sequence '->') : "Log in"
|    |
|    +-- (Condition) : IsState(Connected)?
|    +-- (Action)    : SendLoginReq()
|
|--- (Sequence '->') : "Act in lobby"
|    |
|    +-- (Condition) : IsState(InLobby)?
|    +-- (Action)    : Wait(random 1-3 s)
|    +-- (Probabilistic Selector '%?') : "Choose lobby action"
|        |
|        +-- [55%] (Action)    : SendQuickJoinReq()       // join the auction closing soonest
|        +-- [20%] (Action)    : SendCreateAuctionReq()   // list a random item (30-90 s)
|        +-- [15%] (Action)    : SendAuctionListReq()     // browse auctions
|        +-- [10%] (Action)    : DoNothing() (Idle)
|
|--- (Sequence '->') : "Act in auction"
     |
     +-- (Condition) : IsState(InAuction)?
     +-- (Action)    : Wait(random 0.5-2 s)
     +-- (Selector '?') : "Decide on a bid"
         |
         +-- (Sequence '->') : "Sellers only watch"
         |    +-- (Condition) : AmISeller?
         |    +-- (Action)    : DoNothing()
         |
         +-- (Sequence '->') : "Already winning: wait"
         |    +-- (Condition) : AmIHighestBidder?
         |    +-- (Action)    : DoNothing()
         |
         +-- (Sequence '->') : "Last-second bid"
         |    +-- (Condition) : IsClosingSoon? (time left <= 10 s)
         |    +-- (Condition) : CanAffordNextBid? (current price + increment <= max willingness to pay)
         |    +-- (Probabilistic Selector '%?')
         |        +-- [80%] (Action) : SendBid(minimum increment)
         |        +-- [20%] (Action) : DoNothing()
         |
         +-- (Sequence '->') : "Regular bid"
         |    +-- (Condition) : CanAffordNextBid?
         |    +-- (Probabilistic Selector '%?')
         |        +-- [50%] (Action) : SendBid(minimum increment)
         |        +-- [20%] (Action) : SendBid(jump: increment x 2-5)
         |        +-- [30%] (Action) : DoNothing() (wait and see)
         |
         +-- (Probabilistic Selector '%?') : "Give up (price above max willingness to pay)"
              +-- [30%] (Action) : SendLeaveAuctionReq()
              +-- [70%] (Action) : DoNothing() (stay to watch the result)
```

---

## 3. Build

- Developed on macOS (Apple Silicon) with Apple clang (C++20) and CMake 3.24 or later.
- IDE: VS Code with the CMake Tools, clangd, and CodeLLDB extensions. CLion also works: open the folder that contains `CMakeLists.txt` as a project.
- Every program (`server`, `client`, `bot`) depends on the `common` library.
- Unit tests use GoogleTest, which is downloaded automatically the first time the build is configured (network required).

```shell
# Release build
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j

# Unit tests
ctest --test-dir build --output-on-failure

# (Optional) Builds for catching memory errors / data races
cmake -S . -B build-asan -DCMAKE_BUILD_TYPE=Debug -DENABLE_ASAN=ON && cmake --build build-asan -j
cmake -S . -B build-tsan -DCMAKE_BUILD_TYPE=Debug -DENABLE_TSAN=ON && cmake --build build-tsan -j
```

---

## 4. Run

Binaries are written to `build/bin`. Open terminals and start them in this order.

1. **Server** (first terminal)

    > Listens on port 9000. Stop it with `Ctrl+C`.

    ```shell
    ./build/bin/AuctionServer
    ```

2. **Client** (second terminal; you can run several)

    > Enter a user ID, then use the commands below.

    ```shell
    ./build/bin/AuctionClient
    ```

    | Command | Description |
    |---|---|
    | `/list` | List ongoing auctions |
    | `/create <item name> <starting price> <duration (s)>` | Create an auction and join it (e.g. `/create Old camera 1000 60`) |
    | `/join <auction ID>` | Join an auction |
    | `/quick` | Quick-join the auction closing soonest |
    | `/bid <amount>` | Place a bid (e.g. `/bid 1500`) |
    | `/status` | Show the current auction (price, highest bidder, time left) |
    | `/leave` | Leave the auction |
    | `/balance` | (Extension) Show balance and held deposit |
    | `/exit` | Quit |

3. **Bot client** (third terminal)

    > Starts bots for load testing. You will be asked for the number of bots (N).
    > Each bot holds a socket, and the server holds one per bot. The default open-file soft limit on macOS can be as low as 256, so check `ulimit -n` and raise it in **both the server and bot terminals** before running many bots.

    ```shell
    ulimit -n            # check the current limit
    ulimit -n 4096       # raise it if it is lower
    ./build/bin/AuctionBotClient
    ```
