#include "network/cluster.hpp"

#include "core/config.hpp"

#include <algorithm>
#include <iterator>
#include <mutex>

namespace netlab {

Cluster::Cluster(Metrics& metrics, int initialNodes) : metrics_(metrics) {
    for (int i = 0; i < initialNodes; ++i) addNode();
}

std::optional<NodeId> Cluster::addNode() {
    std::unique_lock lock(mutex_);
    if (std::ssize(nodes_) >= config::kMaxNodes) return std::nullopt;

    const NodeId id = static_cast<NodeId>(nodes_.size()) + 1;
    nodes_.push_back(std::make_unique<Node>(id, config::serviceTimeOf(id), metrics_));
    topology_.addNode(id);
    nodes_.back()->start();
    return id;
}

int Cluster::size() const {
    std::shared_lock lock(mutex_);
    return static_cast<int>(nodes_.size());
}

bool Cluster::isUp(NodeId id) const {
    std::shared_lock lock(mutex_);
    return exists(id) && node(id).isUp();
}

void Cluster::crash(NodeId id) {
    std::unique_lock lock(mutex_);
    if (exists(id)) node(id).crash();
}

void Cluster::restart(NodeId id) {
    std::unique_lock lock(mutex_);
    if (exists(id)) node(id).start();
}

void Cluster::setPartitioned(bool partitioned) {
    std::unique_lock lock(mutex_);
    topology_.setPartitioned(partitioned);
}

bool Cluster::isPartitioned() const {
    std::shared_lock lock(mutex_);
    return topology_.isPartitioned();
}

std::vector<NodeId> Cluster::routeTo(NodeId target) const {
    std::shared_lock lock(mutex_);
    return topology_.shortestPath(kGatewayId, target, [this](NodeId id) { return isAlive(id); });
}

std::vector<NodeId> Cluster::reachableNodes() const {
    std::shared_lock lock(mutex_);
    return reachableFromGateway();
}

void Cluster::deliver(const Request& request) {
    std::shared_lock lock(mutex_);
    node(request.target).receive(request);
}

std::vector<NodeSnapshot> Cluster::nodeSnapshots() const {
    std::shared_lock lock(mutex_);
    const std::vector<NodeId> reachable = reachableFromGateway();

    std::vector<NodeSnapshot> snapshots;
    for (const auto& node : nodes_) {
        const GridPosition position = Topology::positionOf(node->id());
        snapshots.push_back({
            .id = node->id(),
            .row = position.row,
            .column = position.column,
            .up = node->isUp(),
            .reachable = std::ranges::find(reachable, node->id()) != reachable.end(),
            .serviceTime = node->serviceTime(),
            .queueLength = node->queueLength(),
            .queueCapacity = node->queueCapacity(),
            .inFlight = metrics_.inFlight(node->id()),
            .completed = metrics_.completedBy(node->id()),
        });
    }
    return snapshots;
}

std::vector<LinkSnapshot> Cluster::linkSnapshots() const {
    std::shared_lock lock(mutex_);
    std::vector<LinkSnapshot> snapshots;
    for (const Link& link : topology_.links()) {
        const bool cut = topology_.isCut(link.from, link.to);
        snapshots.push_back({
            .from = link.from,
            .to = link.to,
            .cut = cut,
            .usable = !cut && isAlive(link.from) && isAlive(link.to),
        });
    }
    return snapshots;
}

bool Cluster::exists(NodeId id) const {
    return id >= 1 && id <= std::ssize(nodes_);
}

bool Cluster::isAlive(NodeId id) const {
    return id == kGatewayId || (exists(id) && node(id).isUp());
}

Node& Cluster::node(NodeId id) const {
    return *nodes_[static_cast<std::size_t>(id - 1)];
}

std::vector<NodeId> Cluster::reachableFromGateway() const {
    return topology_.reachableFrom(kGatewayId, [this](NodeId id) { return isAlive(id); });
}

}  // namespace netlab
