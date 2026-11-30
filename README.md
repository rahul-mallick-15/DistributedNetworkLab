# Distributed Network Lab

A live, interactive simulation of a small server cluster, drawn in the terminal.
Pure standard **C++20**, no third-party dependencies.

Crash nodes, partition the network, add latency, spike the traffic or switch the load
balancer, and watch requests reroute, queue up, time out and recover in real time.

```
================================ DISTRIBUTED NETWORK LAB =================================
                      [================= GATEWAY ==================]
                           |                 :                 |
                      [ NODE 1 ]........[ NODE 2 ]........[ NODE 3 ]
                           |                 :                 |
                      [ NODE 4 ]========[ NODE 5 ]--------[ NODE 6 ]
------------------------------------------------------------------------------------------
  NODE  STATE         SPEED        QUEUE                             IN FLIGHT   PROCESSED
  1     UP            4 ms/req     [#...................]    3/250           6        2187
  2     DOWN          6 ms/req     [....................]    0/250           0        1740
  3     UP            10 ms/req    [#...................]    4/250           5        1397
  4     UP            5 ms/req     [#...................]    2/250           5        2013
  5     UP            8 ms/req     [....................]    0/250           4        1723
  6     UP            4 ms/req     [#...................]    3/250           5        2038
------------------------------------------------------------------------------------------
 NODES      6 total, 5 active, 1 failed              BALANCER   least-connections
 THROUGHPUT 768 req/s                                TRAFFIC    800 req/s
 LATENCY    21 ms avg, 72 ms max                     NETWORK    normal
 REQUESTS   11232 sent, 11098 completed, 25 in flight
 DROPPED    109 total: 39 node down, 0 unreachable, 70 overloaded
------------------------------------------------------------------------------------------
     9.5s  Load balancer switched to least-connections
    12.6s  Node 2 crashed
    12.8s  Health check: serving nodes are now 1 3 4 5 6
------------------------------------------------------------------------------------------
 [1-9] crash/restart  [A] add node  [K] kill random  [R] restart all  [X] reset  [Q] quit
 [T] traffic spike  [L] balancer  [N] partition  [D] latency  [P] pause  [+/-] rate
```

*Node 2 has just crashed. Its links are dotted, and traffic for node 5 now detours through
node 4 (`====` marks a link that carries traffic). About 40 requests were lost before the
health check noticed the crash.*

## Build and run

You need a C++20 compiler (GCC 11+, Clang 18+ or Visual Studio 2022) and, optionally, CMake 3.20+.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release   # with MinGW on Windows, add: -G Ninja
cmake --build build --config Release
ctest --test-dir build -C Release                # run the tests
./build/netlab                                   # Windows: build\netlab.exe (Visual Studio: build\Release\netlab.exe)
```

Without CMake:

```sh
g++ -std=c++20 -O2 -pthread -Isrc src/main.cpp src/*/*.cpp -o netlab                        # bash / zsh
g++ -std=c++20 -O2 -Isrc (Get-ChildItem src -Recurse -Filter *.cpp).FullName -o netlab.exe  # PowerShell
```

Use a terminal of at least **90 × 32** characters (27 rows are enough for the default
6 nodes). Windows Terminal, the VS Code terminal and any macOS or Linux terminal work.

## Controls

| Key | Action |
| --- | --- |
| `1`-`9` | Crash a node, or restart it if it is down |
| `A` | Add a node (up to 9) |
| `K` | Kill a random node ("chaos monkey") |
| `R` | Restart every crashed node |
| `T` | Traffic spike: 1,000 extra requests at once |
| `L` | Switch the load balancer: round-robin / least-connections |
| `N` | Toggle a network partition between the first and the second row |
| `D` | Toggle a slow network: +25 ms on every hop |
| `P` | Pause / resume client traffic |
| `+` / `-` | Change the traffic rate by 100 requests per second |
| `X` | Reset the simulation |
| `Q` | Quit (Ctrl+C works too, and also restores the terminal) |

## A five-minute demo

1. **Round-robin overloads slow nodes.** Node 3 needs 10 ms per request, node 1 only 4 ms.
   Round-robin gives every node the same share, so node 3's queue fills up and requests
   start being dropped as *overloaded*.
2. **Press `L`.** Least-connections sends each request to the node with the fewest
   requests in flight. Node 3 drains, and the drops stop.
3. **Press `2`.** Node 2 crashes and its queued requests are lost (*node down*). For up to
   500 ms the load balancer keeps sending requests to it, because health checks run
   periodically (the failure-detection delay). Then traffic reroutes around it.
4. **Press `N`.** Rows 2 and 3 are cut off from the gateway. The rest of the cluster
   must take all the traffic, overloads, and drops requests: a cascading failure.
   Press `N` again to heal, then `R` to restart the crashed node.
5. **Press `D`.** Every hop gets 25 ms slower. Throughput stays the same, but latency and
   the number of requests in flight go up (Little's law).
6. **Press `T`, or hold `+`.** Queues absorb a burst and then drain. Beyond about
   1,100 req/s (the capacity of 6 nodes), throughput levels off while latency explodes.

## How it works

### Threads

```
UI thread        keys -> Simulation commands; snapshot() -> renderDashboard() -> Terminal
traffic thread   TrafficGenerator: LoadBalancer::pick() -> Network::send()
network thread   Network: sleeps until the next request is due -> Cluster::deliver()
node threads     one per Node: BlockingQueue::pop() -> simulated work -> Metrics
```

### Life of a request

1. The **traffic generator** creates the request, and the **load balancer** picks a
   healthy node for it.
2. The **network** finds the shortest route from the gateway (breadth-first search over
   live nodes and uncut links) and adds up the latency of each hop. The request then waits
   "on the wire" in a priority queue ordered by arrival time.
3. When the request is due, the network's dispatcher thread puts it into the target
   node's **inbox**, a bounded queue. If the inbox is full, the request is dropped as
   *overloaded*. If the node has crashed, it is dropped as *node down*.
4. The **node's** worker thread processes it, and **metrics** record the latency.

Every request ends exactly once, either completed or dropped. The tests check that
invariant while nodes crash and the network partitions.

### Source map

| File | Responsibility | C++ you can point at |
| --- | --- | --- |
| [core/blocking_queue.hpp](src/core/blocking_queue.hpp) | Bounded producer/consumer queue | `std::mutex`, `std::condition_variable_any`, `std::stop_token`, templates |
| [core/metrics.cpp](src/core/metrics.cpp) | Lock-free counters | `std::atomic`, `compare_exchange_weak`, reasoning about load order |
| [core/event_log.cpp](src/core/event_log.cpp) | Recent events for the UI | Short critical sections |
| [network/topology.cpp](src/network/topology.cpp) | The graph; routing | Breadth-first search, `std::map`, `std::queue`, ranges |
| [network/node.cpp](src/network/node.cpp) | A server with its own worker thread | `std::jthread`, RAII, crash and restart |
| [network/cluster.cpp](src/network/cluster.cpp) | Nodes plus topology | `std::shared_mutex` (reader-writer lock), `std::unique_ptr` |
| [network/network.cpp](src/network/network.cpp) | Latency and delayed delivery | `std::priority_queue`, timed waits with `wait_until` |
| [simulation/load_balancer.cpp](src/simulation/load_balancer.cpp) | Round-robin / least-connections, health checks | `std::ranges::min_element` with a projection |
| [simulation/traffic_generator.cpp](src/simulation/traffic_generator.cpp) | The clients | Atomics for settings shared across threads, rate control |
| [simulation/simulation.cpp](src/simulation/simulation.cpp) | Wires everything; UI commands | Construction and destruction order |
| [ui/dashboard.cpp](src/ui/dashboard.cpp) | Draws a frame | Pure function over value snapshots |
| [ui/terminal.cpp](src/ui/terminal.cpp) | Raw keyboard input and ANSI output | RAII, pimpl, isolating platform code |

## Design decisions

- **Why C++20?** `std::jthread` and `std::stop_token` give threads that join themselves
  and can be cancelled cleanly. Ranges and designated initializers make the code shorter
  and clearer. GCC, Clang and MSVC all support these features. C++23 adds nothing this
  project needs, and compiler support for features like `std::print` is still patchy
  (GCC 12 has neither `std::print` nor `std::format`). With C++17, every thread would need
  manual join and stop-flag code.
- **A simulated network, not sockets.** Standard C++ has no sockets: Winsock and BSD
  sockets differ. Simulating the network keeps the code portable and makes latency,
  failures and partitions controllable. `Network` is the one class to replace in order to
  run over TCP.
- **Accurate timing on a coarse OS timer.** Sleeping 4 ms per request would really sleep
  up to 15 ms on Windows. Instead, each node tracks when it will be free again ("busy
  until", an idea from discrete-event simulation). The traffic generator carries fractions
  of a request over to the next tick.
- **No deadlocks by design.** A component never calls into another while holding its own
  lock. The only nesting is Cluster then Node, always in that order. Metrics are lock-free.
- **Shutdown order is declaration order.** Every `std::jthread` member is declared last,
  so it stops before the data it uses is destroyed. `Simulation` declares its parts so
  that the traffic stops first, then the network, then the nodes.
- **The UI only sees snapshots.** Rendering works on plain structs, so it never locks or
  disturbs the simulation.

## Ideas for extending it

- A real TCP transport behind `Network` (Winsock or BSD sockets).
- Retries with exponential backoff, timeouts, circuit breakers.
- A third balancing strategy: consistent hashing or weighted round-robin.
- Latency percentiles (p50 and p99) from a histogram.
- Leader election (Bully or Raft) running over the same simulated network.
