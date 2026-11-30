#include "network/topology.hpp"

#include <algorithm>
#include <queue>

namespace netlab {

GridPosition Topology::positionOf(NodeId id) {
    return {.row = (id - 1) / config::kGridColumns, .column = (id - 1) % config::kGridColumns};
}

void Topology::addNode(NodeId id) {
    const GridPosition position = positionOf(id);
    connect(position.row == 0 ? kGatewayId : id - config::kGridColumns, id);  // upwards
    if (position.column > 0) connect(id - 1, id);                              // to the left
}

void Topology::connect(NodeId from, NodeId to) {
    neighbours_[from].push_back(to);
    neighbours_[to].push_back(from);
    links_.push_back({.from = from, .to = to});
}

bool Topology::isCut(NodeId a, NodeId b) const {
    if (!partitioned_ || a == kGatewayId || b == kGatewayId) return false;
    const int rowA = positionOf(a).row;
    const int rowB = positionOf(b).row;
    return std::min(rowA, rowB) == 0 && std::max(rowA, rowB) == 1;
}

std::map<NodeId, NodeId> Topology::search(NodeId from, const IsAlive& canEnter) const {
    std::map<NodeId, NodeId> previousHop{{from, from}};
    std::queue<NodeId> frontier;
    frontier.push(from);

    while (!frontier.empty()) {
        const NodeId current = frontier.front();
        frontier.pop();
        for (const NodeId next : neighbours_[current]) {
            if (previousHop.contains(next) || isCut(current, next) || !canEnter(next)) continue;
            previousHop[next] = current;
            frontier.push(next);
        }
    }
    return previousHop;
}

std::vector<NodeId> Topology::shortestPath(NodeId from, NodeId to, const IsAlive& isAlive) const {
    const auto previousHop = search(from, [&](NodeId id) { return id == to || isAlive(id); });
    if (!previousHop.contains(to)) return {};

    // Walk back from the destination, then flip the route around.
    std::vector<NodeId> path{to};
    while (path.back() != from) path.push_back(previousHop.at(path.back()));
    std::ranges::reverse(path);
    return path;
}

std::vector<NodeId> Topology::reachableFrom(NodeId from, const IsAlive& isAlive) const {
    std::vector<NodeId> reachable;
    for (const auto& entry : search(from, isAlive)) {  // std::map iterates in ascending order
        if (entry.first != from) reachable.push_back(entry.first);
    }
    return reachable;
}

}  // namespace netlab
