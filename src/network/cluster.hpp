#pragma once

#include "core/metrics.hpp"
#include "core/snapshot.hpp"
#include "core/types.hpp"
#include "network/node.hpp"
#include "network/topology.hpp"

#include <memory>
#include <optional>
#include <shared_mutex>
#include <vector>

namespace netlab {

// All nodes, plus the wiring between them.
//
// Thread-safe. Routing happens for every request, on several threads, while the topology
// only changes when the user presses a key. A reader-writer lock fits that pattern: lookups
// share the lock, changes take it exclusively.
class Cluster {
public:
    Cluster(Metrics& metrics, int initialNodes);

    std::optional<NodeId> addNode();  // std::nullopt when the grid is full
    int size() const;
    bool isUp(NodeId id) const;
    void crash(NodeId id);
    void restart(NodeId id);
    void setPartitioned(bool partitioned);
    bool isPartitioned() const;

    std::vector<NodeId> routeTo(NodeId target) const;  // from the gateway; empty if there is none
    std::vector<NodeId> reachableNodes() const;        // running and routable from the gateway
    void deliver(const Request& request);              // hand a request to its target node

    std::vector<NodeSnapshot> nodeSnapshots() const;
    std::vector<LinkSnapshot> linkSnapshots() const;

private:
    // These helpers expect the caller to hold mutex_.
    bool exists(NodeId id) const;
    bool isAlive(NodeId id) const;  // the gateway is always alive
    Node& node(NodeId id) const;
    std::vector<NodeId> reachableFromGateway() const;

    Metrics& metrics_;
    mutable std::shared_mutex mutex_;
    Topology topology_;
    std::vector<std::unique_ptr<Node>> nodes_;  // nodes_[i] has id i + 1
};

}  // namespace netlab
