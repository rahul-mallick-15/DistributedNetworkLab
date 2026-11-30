#pragma once

#include "core/config.hpp"
#include "core/types.hpp"

#include <array>
#include <functional>
#include <map>
#include <vector>

namespace netlab {

struct GridPosition {
    int row = 0;
    int column = 0;
};

// An undirected cable between two machines. `from` is always the smaller id.
struct Link {
    NodeId from = kGatewayId;
    NodeId to = kGatewayId;
};

// The wiring of the network, as a graph:
//
//      GATEWAY
//      |  |  |      The gateway is wired to every node in the first row.
//      1--2--3      Every node is wired to its upper and left neighbour.
//      |  |  |      A partition cuts every link between the first and the second row.
//      4--5--6
//
// A plain data structure without threads or locks; Cluster guards it.
class Topology {
public:
    using IsAlive = std::function<bool(NodeId)>;

    void addNode(NodeId id);
    void setPartitioned(bool partitioned) { partitioned_ = partitioned; }
    bool isPartitioned() const { return partitioned_; }
    bool isCut(NodeId a, NodeId b) const;
    const std::vector<Link>& links() const { return links_; }

    // Route with the fewest hops (breadth-first search). Every hop costs about the same, so
    // the fewest hops also means the lowest latency. Dead nodes cannot forward traffic, but
    // a dead destination is still routable: the request travels there and is lost on arrival.
    // Returns the route including both ends, or an empty vector if there is none.
    std::vector<NodeId> shortestPath(NodeId from, NodeId to, const IsAlive& isAlive) const;

    // Every live node that `from` can reach, in ascending order.
    std::vector<NodeId> reachableFrom(NodeId from, const IsAlive& isAlive) const;

    static GridPosition positionOf(NodeId id);

private:
    // Breadth-first search. Maps every node it reaches to the previous hop on a shortest route.
    std::map<NodeId, NodeId> search(NodeId from, const IsAlive& canEnter) const;
    void connect(NodeId from, NodeId to);

    std::array<std::vector<NodeId>, config::kMaxNodes + 1> neighbours_{};
    std::vector<Link> links_;
    bool partitioned_ = false;
};

}  // namespace netlab
