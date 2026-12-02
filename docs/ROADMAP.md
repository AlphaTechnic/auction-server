# Roadmap

The plan and progress checklist for auction-server.
The project moves forward in very small steps: one task, one pull request.

---

## Workflow

1. **One task = one pull request.** A task's diff stays around 30–150 lines. A task that introduces more than one new concept gets split.
2. **One branch per task.** Branch off `main` as `p<phase>-<task>-<slug>` (e.g. `p2-3-connection-close`), and commit and push to it as often as needed.
3. **PR title:** `[P2-3] Handle connection close (EV_EOF)`. It becomes the commit title on `main`.
4. **Check before merging.** Run the task's **Check** item. Once tests exist, `cmake --build build && ctest --test-dir build` must pass.
5. **Squash merge only.** Each PR lands on `main` as a single commit, and its branch is deleted after the merge.
6. **Track progress in the same PR:** tick the task here, and tick the matching README requirement when a feature is complete.

---

## Key Design Decisions

1. **Start with a single-threaded kqueue event loop.**
   - All logic runs on one thread, so there are no locks.
   - Multithreading (N I/O threads + 1 logic thread) comes later as an extension (P13).
2. **Keep domain logic apart from networking.**
   - `Auction` knows nothing about sockets or clocks; it takes `now` as an argument.
   - That makes deterministic unit tests (GoogleTest) possible without sleeping.
3. **Time:** the server uses `steady_clock` and sends clients the **remaining milliseconds**, so server and client clocks never need to agree.
4. **Use kqueue for everything that waits.**
   - Socket reads/writes: `EVFILT_READ`, `EVFILT_WRITE`
   - Auction closing: one-shot `EVFILT_TIMER`, ident = auctionID
   - 1-second housekeeping (session timeouts, history purge): `EVFILT_TIMER`
   - Ctrl+C shutdown: `EVFILT_SIGNAL`
5. **Packet format**
   - Fixed-size structs packed with `#pragma pack`.
   - Fixed-width integers (`uint16_t`/`int32_t`/`int64_t`), with sizes pinned by `static_assert`.
   - **The header length is validated** before a packet is parsed.
   - The only variable-length packet is the auction list response (count + array).
6. **One cleanup path.** Every session teardown (lobby, auction room, timers) goes through `SessionManager::Close()`.

### Directory Layout (once core features are done)

```
auction-server/
├── CMakeLists.txt            # root: C++20, warnings, ENABLE_ASAN/ENABLE_TSAN, binaries → build/bin
├── README.md
├── docs/ROADMAP.md           # this file
├── common/                   # static library shared by server/client/bot
│   ├── Protocol.h            # packet definitions
│   ├── PacketFramer.h/.cpp   # TCP stream → packets, with header validation
│   ├── StringUtil.h          # copy into / read from fixed-size char arrays
│   └── TcpClient.h/.cpp      # blocking socket + receive thread (client and bot)
├── server/
│   ├── main.cpp
│   ├── net/EventLoop.h/.cpp      # kqueue wrapper
│   ├── net/Socket.h/.cpp         # non-blocking, SO_REUSEADDR, SO_NOSIGPIPE, TCP_NODELAY
│   ├── net/Session.h/.cpp        # fd, PacketFramer, send buffer, state, lastActivity
│   ├── net/SessionManager.h/.cpp # accept, fd → Session, single Close() path
│   ├── PacketHandler.h/.cpp      # per-packet-type handling
│   ├── game/Auction.h/.cpp       # pure domain logic ← main unit-test target
│   ├── game/AuctionRoom.h/.cpp   # Auction + participants + broadcast
│   ├── game/AuctionManager.h/.cpp
│   ├── game/Lobby.h/.cpp
│   ├── game/Account.h/.cpp       # (extension) balance / deposit
│   └── db/Database.h/.cpp        # bid/result history in a deque + 7-day purge
├── client/   main.cpp, CommandParser.h/.cpp (pure, tested), PacketHandler.h/.cpp, AuctionView.h (local state)
├── bot/      main.cpp, BehaviorTree.h, Bot.h/.cpp, BotNodes.h/.cpp, BotUtility.h/.cpp
└── tests/    PacketFramerTest, StringUtilTest, AuctionTest, AuctionManagerTest, CommandParserTest, BehaviorTreeTest, ...
```

### Protocol (summary)

| Client → Server | Server → Client |
|---|---|
| `LoginReq{userID[16]}` | `LoginRes{result: Ok/InvalidID/DuplicateID}` |
| `HeartbeatReq{}` | (no reply; only refreshes lastActivity) |
| `AuctionListReq{}` | `AuctionListRes{count, AuctionSummary[]}` ← variable length |
| `CreateAuctionReq{itemName[32], startPrice, durationSec}` | `CreateAuctionRes{result, AuctionSnapshot}` |
| `JoinAuctionReq{auctionID}` / `QuickJoinReq{}` | `JoinAuctionRes{result: Ok/NotFound/Full/Closed/NotInLobby, AuctionSnapshot}` |
| `LeaveAuctionReq{}` | `LeaveAuctionRes{result}` |
| `BidReq{auctionID, amount}` | `BidRes{result: Accepted/TooLow/SelfBid/AlreadyHighest/Closed/NotInAuction/InsufficientBalance, currentPrice}` |
| | `BidNtf{auctionID, bidderID, amount, remainingMs}` → everyone in the room |
| | `AuctionClosedNtf{auctionID, sold, winnerID, finalPrice}` → everyone in the room (then all return to the lobby) |
| | (extension) `BalanceNtf{balance, held}` |

- `AuctionSnapshot` = {auctionID, itemName, sellerID, currentPrice, highestBidderID, remainingMs, participantCount}
- `AuctionSummary` = {auctionID, itemName, currentPrice, remainingMs, participantCount}

### Constants

| Name | Value |
|---|---|
| Port | 9000 |
| Auction room capacity | 50 |
| Minimum bid increment | 100 |
| Auction duration | 30–300 s |
| Anti-sniping | a bid with < 10 s left moves the close time to now + 10 s |
| Session timeout / heartbeat | 60 s / 20 s |
| History retention / purge interval | 7 days / 1 hour |
| Send buffer limit | 1 MB (the connection is dropped beyond it) |
| (Extension) Starting balance | 100,000 |

---

## Milestones

| Milestone | Phases | What works at the end |
|---|---|---|
| **M1** | P0–P2 | Build/test setup + a kqueue server that echoes to many `nc` clients at once |
| **M2** | P3–P5 | A terminal client that logs in over the packet protocol; timeouts and heartbeats |
| **M3** | P6–P9 | **A complete auction played by humans in the terminal** (create → bidding war → anti-sniping extension → award) |
| **M4** | P10–P11 | History + 1,000-bot load test; every core requirement ticked |
| **M5** | P12 | (Extension) Balance & deposit |
| **M6** | P13 | (Extension) Multithreading |

---

## Tasks

### P0. Project Setup & Docs
- [x] **0-1 Create the repository**
  - What: `git init`, `.gitignore`, `.gitattributes`, `.editorconfig`
  - Check: `git status`
- [x] **0-2 Write README.md**: requirements, bot behavior tree, build and run instructions
- [x] **0-3 docs/ROADMAP.md**: this file
- [x] **0-4 Create the GitHub remote**
  - What: create the GitHub repository and push `main`. P0-1–P0-3 form the initial history and are committed to `main` directly; every task after this goes through a PR.
  - Settings: squash merging only, the PR title as the squash commit title, and automatic branch deletion after merge
  - Check: `git remote -v`; the repository settings allow squash merging only
- [x] **0-5 CMake skeleton**
  - What: root `CMakeLists.txt` + `common` (static library) + hello-world `main` for `server`/`client`/`bot`. Binaries go to `build/bin`.
  - Learn: targets, `target_link_libraries`, PUBLIC/PRIVATE propagation
  - Check: each of the three binaries prints hello
- [x] **0-6 Compiler options**
  - What: C++20, `-Wall -Wextra -Wpedantic`, `ENABLE_ASAN`/`ENABLE_TSAN` options
  - Learn: what sanitizers catch, and why leaks are checked with macOS `leaks` instead (Apple's ASan has no leak detection)
  - Check: ASan catches a deliberately planted buffer overflow (reverted, not committed)
- [x] **0-7 Hook up GoogleTest**
  - What: `FetchContent`, `tests/SanityTest.cpp`
  - Check: `ctest` reports 1 passed
- [x] **0-8 IDE setup** (no code change): open the project in VS Code (CMake Tools, clangd, CodeLLDB), set up launch configurations, practice breakpoint debugging

### P1. POSIX Sockets Warm-up (blocking echo)
- [ ] **1-1 Blocking echo server** (one client at a time)
  - What: socket → bind → listen → accept → recv/send loop
  - Learn: the POSIX socket API, file descriptors, `errno`
  - Check: `nc 127.0.0.1 9000`
- [ ] **1-2 SO_REUSEADDR**
  - What: restart the server right away, reproduce "Address already in use", then fix it with the option
  - Learn: TIME_WAIT
- [ ] **1-3 Blocking echo client** (client target): connect → send one line from stdin → print the reply
- [ ] **1-4 Experiment** (no code change): start two clients; the second gets no reply. This shows why multiplexing is needed.

### P2. kqueue Event Loop (single thread)
- [ ] **2-1 Accept with kqueue**
  - What: make the listening socket non-blocking, create a `kqueue()`, register `EVFILT_READ`, and accept until EAGAIN when the event fires
  - Learn: `EV_SET`, the two jobs of `kevent()` (register/wait), the readiness model
  - Check: connection logs for three `nc` clients
- [ ] **2-2 kqueue echo**
  - What: register client sockets as non-blocking too; on a read event, recv until EAGAIN and send the data back
  - Check: several `nc` clients echo at the same time (compare with 1-4)
- [ ] **2-3 Connection close**
  - What: `recv() == 0`, `EV_EOF`, or an error → `close()`
  - Learn: closing an fd silently removes its kqueue registrations
  - Check: no fd leaks in `lsof -p <pid>`
- [ ] **2-4 SIGPIPE protection**: `SO_NOSIGPIPE`. First reproduce, with a tiny client, the server dying when it writes to a closed socket.
- [ ] **2-5 Refactor into an EventLoop class**
  - What: owns the kqueue fd (RAII); `AddReader`/`Remove`/`Run`/`Stop`; events dispatch to callbacks
  - Check: behavior unchanged
- [ ] **2-6 Introduce Session / SessionManager**
  - What: fd → `unique_ptr<Session>`; a single `Close()` cleanup path
  - Check: after repeated connect/disconnect, the ASan build reports no errors and `leaks <pid>` on the normal build reports 0 leaks
- [ ] **2-7 Graceful shutdown**
  - What: receive SIGINT through `EVFILT_SIGNAL`, stop the loop, and clean up every session
  - Check: Ctrl+C → "Server stopped", no ASan reports

### P3. Packet Framing (TCP is a stream)
- [ ] **3-1 Protocol.h basics**
  - What: `PacketHeader{uint16_t size; uint16_t type}`, `PacketType`, `#pragma pack`, `static_assert`, constants
  - Learn: padding/alignment, endianness
- [ ] **3-2 StringUtil**
  - What: copy into / read from fixed-size char arrays with guaranteed null termination
  - Check: unit tests for the edges (exactly N, longer than N)
- [ ] **3-3 PacketFramer**
  - What: `Append(data, len)` → callback for each complete packet
  - Check: unit tests (one packet, two packets glued together, one byte at a time, header arriving first)
- [ ] **3-4 PacketFramer defenses**
  - What: error out when `size < header size` or `size > max`
  - Check: a test with `size = 0`, which would otherwise loop forever, passes
- [ ] **3-5 Wire the framer into the server**
  - What: one PacketFramer per session; log packet types; drop the connection on framing errors; remove the echo
- [ ] **3-6 TcpClient** (common)
  - What: connect / SendPacket / receive thread + framer + callback / Disconnect
  - Check: the server logs a HeartbeatReq sent by the client

### P4. Send Buffer (the core of sending with kqueue)
- [ ] **4-1 Session::Send**
  - What: try `send` right away and queue whatever bytes are left in the send buffer
  - Learn: partial writes
- [ ] **4-2 EVFILT_WRITE**
  - What: enable the write event while the buffer has data, flush when it fires, and disable it once the buffer is empty
  - Check: watch the enable/disable logs
- [ ] **4-3 Send buffer limit (1 MB)**: drop the connection beyond it. Verified for real in P11-7 with `kill -STOP`.
- [ ] **4-4 TCP_NODELAY**
  - Learn: Nagle's algorithm and small-packet latency

### P5. Login, Lobby & Heartbeat
- [ ] **5-1 LoginReq/Res**
  - What: validate the ID, reject duplicate logins, move the session from Connected → InLobby
  - Check: logging in twice with the same ID rejects the second attempt
- [ ] **5-2 Client skeleton**: ask for an ID at startup → print the login result → command loop (`/exit`)
- [ ] **5-3 Extract CommandParser**
  - What: a pure function from a string to a Command struct; item names may contain spaces, as in `/create Old camera 1000 60`
  - Check: unit tests
- [ ] **5-4 Allowed packets per state**
  - What: a pure `IsAllowed(state, type)` function; packets sent before login are ignored
  - Check: unit tests
- [ ] **5-5 Housekeeping timer + session timeout**
  - What: a 1-second `EVFILT_TIMER` closes sessions that have been silent for 60 seconds
  - Learn: why closing a socket from another thread is dangerous with kqueue (the registration vanishes without a notification, so the session leaks)
  - Check: an idle `nc` connection gets dropped (shorten the constant to 5 s while testing)
- [ ] **5-6 Client heartbeat (20 s)**
  - Check: an idle client stays connected for well over 60 seconds

### P6. Auction Domain Logic (no networking, test-driven)
- [ ] **6-1 Auction skeleton**
  - What: id, item name, seller, starting price, current price, highest bidder, close time
  - Learn: why domain logic is kept apart from networking
  - Check: construction test
- [ ] **6-2 PlaceBid(bidder, amount, now)**: Accepted / TooLow. Check: tests.
- [ ] **6-3 Rejection rules**: SelfBid / AlreadyHighest / Closed. Check: a test for each result.
- [ ] **6-4 Closing**: `IsClosed(now)`, `Close()` → {sold, winner, finalPrice}, including unsold auctions. Check: tests.
- [ ] **6-5 Anti-sniping extension**
  - What: a bid with < 10 s left moves the close time to now + 10 s
  - Check: tested without sleeping, thanks to injected time
- [ ] **6-6 AuctionManager**
  - What: Create (issues IDs) / Find / Remove / List / quick-join candidate (closing soonest, has room, still open)
  - Check: tests

### P7. Create, List, Join & Leave Auctions
- [ ] **7-1 Packet definitions**
  - What: AuctionSnapshot/Summary, Create/Join/QuickJoin/Leave/List packets, result enums, `static_assert`
- [ ] **7-2 AuctionRoom**: Auction + participant list + Broadcast + capacity of 50
- [ ] **7-3 Create auction**
  - What: validate input (item name, starting price > 0, 30–300 s) → create the room and auto-join the seller → reply with a snapshot. Client `/create`.
- [ ] **7-4 Auction list**
  - What: variable-length `AuctionListRes` with a cap on entries. Client `/list` prints a table.
  - Learn: variable-length serialization; why time left is sent in ms
- [ ] **7-5 Join**
  - What: check existence, capacity, closed state, and lobby state, then reply with a snapshot. Client `/join`.
- [ ] **7-6 Leave & quick join**: client `/leave`, `/quick`
- [ ] **7-7 Integrate with disconnects**
  - What: `SessionManager::Close()` also removes the session from its auction room
  - Check: killing a client lowers the participant count in `/list`

### P8. Real-time Bidding & Broadcast
- [ ] **8-1 BidReq/BidRes**
  - What: call `Auction::PlaceBid` and reply with the rejection reason. Client `/bid` + reason messages.
- [ ] **8-2 BidNtf broadcast**
  - What: the client prints e.g. `[Auction 3] bob bid 5,000 (42 s left)`
  - Check: watch it live in three terminals
- [ ] **8-3 Client state cache (AuctionView) + `/status`**
  - What: time left = local close time − now
- [ ] **8-4 Show extensions**: print `[Extended] Closing time extended by 10 seconds` when the time left goes up

### P9. Closing Timer & Award
- [ ] **9-1 Per-auction EVFILT_TIMER**
  - What: one-shot, ident = auctionID; log on expiry
  - Learn: timers arrive as events too; idents are scoped per filter
- [ ] **9-2 Close handling**
  - What: `Close()` → `AuctionClosedNtf` → everyone back to the lobby → remove the room. The client prints the result and updates its state.
- [ ] **9-3 Re-arm the timer on extension**
  - What: `EV_ADD` with the same ident updates the timer
  - Check: a last-second bid really does delay the close
- [ ] **9-4 Edge cases**
  - What: the auction continues if the seller leaves or disconnects; it stays open until its close time even with no participants; bids arriving right after the close are rejected
  - Check: manual scenario checklist

### P10. History (in-memory store)
- [ ] **10-1 Record bids and results** in a deque
- [ ] **10-2 7-day purge**
  - What: runs hourly from housekeeping
  - Check: unit test with injected time
- [ ] **10-3 Print stats on shutdown**: total auctions, bids, and awards

### P11. Bot Client (Behavior Tree)
- [ ] **11-1 Behavior tree core**
  - What: Node / Selector / Sequence / ProbabilisticSelector, plus logging and random helpers
  - Check: unit tests for each composite node
- [ ] **11-2 Bot skeleton**
  - What: reuse TcpClient; BotState (Disconnected/Connected/InLobby/InAuction); connect/login nodes
  - Check: one bot logs in
- [ ] **11-3 Track auction state in the bot**
  - What: update state from snapshots/BidNtf/ClosedNtf and pick the max willingness to pay
- [ ] **11-4 Lobby action nodes**: QuickJoin / Create / List / DoNothing
- [ ] **11-5 Auction action nodes + tree assembly**: AmISeller, AmIHighestBidder, IsClosingSoon, CanAffordNextBid, SendBid(min/jump), Leave
- [ ] **11-6 Bot launcher**: read N, one thread per bot, stop on Enter
- [ ] **11-7 Load test**
  - What: 10 → 100 → 500 → 1,000 bots; server built with ASan, bots with TSan
  - Log packets processed per second and the session count from housekeeping
  - Simulate a slow client with `kill -STOP` to verify the send buffer limit (4-3)

### P12. (Extension) Balance & Deposit
- [ ] **12-1 Account/AccountStore**
  - What: userID → {balance, held}; 100,000 on first login; LoginRes/BalanceNtf; client `/balance`
  - Check: tests
- [ ] **12-2 Available balance check**: available = balance − held; bids above it get InsufficientBalance. Check: tests.
- [ ] **12-3 Hold / release**
  - What: becoming the highest bidder places a hold; the previous highest bidder's hold is released
  - Check: tests, including one user holding deposits across several auctions
- [ ] **12-4 Settlement**
  - What: on award, charge the winner and pay the seller, even if either has disconnected
  - Learn: why accounts are kept separate from sessions
- [ ] **12-5 Invariant checks**
  - What: in debug builds, housekeeping asserts "total money = sum of starting grants" and "held ≤ balance"; bots never bid above their available balance
  - Check: 1,000-bot load test

### P13. (Extension) Multithreading
- [ ] **13-1 Baseline**: record single-threaded throughput with 1,000 bots
- [ ] **13-2 Inter-thread queue**
  - What: mutex + deque, waking the target loop with `EVFILT_USER`
  - Check: unit tests under TSan
- [ ] **13-3 N I/O threads**: each with its own EventLoop; the accept thread hands out fds round-robin
- [ ] **13-4 Receive path**: I/O threads frame packets and push {sessionID, packet} to the logic thread's queue; the logic thread keeps the existing loop (timers, auctions)
- [ ] **13-5 Send path & session lifetime**
  - What: the logic thread refers to sessions by sessionID instead of `Session*`, and asks the owning I/O thread to send or close via messages
  - Learn: use-after-free hazards when a session is freed on another thread
- [ ] **13-6 Load test**: run under TSan, compare throughput, and record the results in the README

---

## Verification

- **Every task**
  - Run the task's **Check** item.
  - `cmake --build build && ctest --test-dir build --output-on-failure` must pass.
- **Networking tasks**
  - Start the server from the ASan build (`build-asan`), connect and disconnect repeatedly, then stop it with Ctrl+C. There must be zero ASan reports.
  - Apple's ASan cannot detect leaks, so repeat the same steps on the normal build and run `leaks <pid>` before stopping the server. It must report 0 leaks.
- **M1 demo**: attach 3–5 `nc` clients at once and confirm the echo. Check `lsof` for fd leaks.
- **M3 demo**, with three client terminals:
  1. A runs `/create Old camera 1000 40`
  2. B and C `/quick` in and start a bidding war (check the rejection reasons too)
  3. Bid within the last 10 seconds and confirm the extension
  4. Receive the award result and return to the lobby
  5. Kill a client and confirm the server keeps running normally
- **M4 demo**
  - Run 1,000 bots for 5 minutes (server with ASan, bots with TSan) with zero errors.
  - Check the throughput logs and the shutdown stats. Every core README requirement must be ticked.
- **M5 demo**: after the bot load test, the invariant assertion (total money conserved) has never failed.
- **M6 demo**: zero race reports with a TSan server and 1,000 bots. Compare throughput with the single-threaded baseline.
