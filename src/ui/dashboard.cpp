#include "ui/dashboard.hpp"

#include "core/config.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <iomanip>
#include <iterator>
#include <sstream>
#include <string_view>
#include <vector>

namespace netlab {
namespace {

// ---- Text helpers ---------------------------------------------------------------------

enum class Color { Default, Gray, Red, Green, Yellow, Cyan };

std::string_view escapeCode(Color color) {
    switch (color) {
        case Color::Gray: return "\x1b[90m";
        case Color::Red: return "\x1b[91m";
        case Color::Green: return "\x1b[92m";
        case Color::Yellow: return "\x1b[93m";
        case Color::Cyan: return "\x1b[96m";
        case Color::Default: break;
    }
    return "\x1b[0m";
}

std::string paint(std::string_view text, Color color) {
    std::string painted(escapeCode(color));
    painted += text;
    painted += escapeCode(Color::Default);
    return painted;
}

// Pad before painting: escape codes take up characters, but no space on screen.
std::string padRight(std::string text, std::size_t width) {
    if (text.size() < width) text.append(width - text.size(), ' ');
    return text;
}

std::string padLeft(std::string text, std::size_t width) {
    if (text.size() < width) text.insert(0, width - text.size(), ' ');
    return text;
}

// Writes `label` over the middle of `line`.
std::string withLabel(std::string line, std::string_view label) {
    line.replace((line.size() - label.size()) / 2, label.size(), label);
    return line;
}

std::string formatMs(double milliseconds) {
    std::ostringstream text;
    text << std::fixed << std::setprecision(milliseconds < 10.0 ? 1 : 0) << milliseconds << " ms";
    return text.str();
}

Color colorOf(const NodeSnapshot& node) {
    if (!node.up) return Color::Red;
    return node.reachable ? Color::Green : Color::Yellow;
}

// ---- Network map ----------------------------------------------------------------------

// A grid of characters to draw the map on. Every cell remembers its colour.
class Canvas {
public:
    Canvas(int height, int width) : cells_(height, std::vector<Cell>(width)) {}

    void write(int row, int column, std::string_view text, Color color) {
        for (const char character : text) {
            cells_.at(row).at(column++) = {character, color};
        }
    }

    std::vector<std::string> lines() const {
        std::vector<std::string> result;
        for (const std::vector<Cell>& row : cells_) {
            std::string line;
            Color current = Color::Default;
            for (const Cell& cell : row) {
                if (cell.color != current) {
                    line += escapeCode(cell.color);
                    current = cell.color;
                }
                line += cell.character;
            }
            line += escapeCode(Color::Default);
            result.push_back(line);
        }
        return result;
    }

private:
    struct Cell {
        char character = ' ';
        Color color = Color::Default;
    };
    std::vector<std::vector<Cell>> cells_;
};

constexpr int kNodeWidth = 10;      // "[ NODE 1 ]"
constexpr int kColumnSpacing = 18;  // from the left edge of one node column to the next
constexpr int kMapWidth = (config::kGridColumns - 1) * kColumnSpacing + kNodeWidth;
constexpr int kMapLeft = (kDashboardWidth - kMapWidth) / 2;

int nodeLeft(int column) { return kMapLeft + column * kColumnSpacing; }
int nodeMiddle(int column) { return nodeLeft(column) + kNodeWidth / 2; }
int nodeLine(int row) { return 2 + 2 * row; }  // line 0 is the gateway, line 1 its links

const NodeSnapshot& findNode(const SimulationSnapshot& snapshot, NodeId id) {
    return *std::ranges::find(snapshot.nodes, id, &NodeSnapshot::id);
}

// Busy links are cyan, idle ones gray, links to dead nodes dotted, partitioned ones a red 'x'.
void drawLink(Canvas& canvas, const SimulationSnapshot& snapshot, const LinkSnapshot& link) {
    const bool busy = link.usable && link.messagesPerSecond > 0;
    const Color color = link.cut ? Color::Red : busy ? Color::Cyan : Color::Gray;
    const NodeSnapshot& to = findNode(snapshot, link.to);

    if (link.from == kGatewayId) {
        canvas.write(1, nodeMiddle(to.column), link.usable ? "|" : ":", color);
        return;
    }
    const NodeSnapshot& from = findNode(snapshot, link.from);
    if (from.row == to.row) {  // horizontal: `from` is the left node
        const char style = busy ? '=' : link.usable ? '-' : '.';
        canvas.write(nodeLine(from.row), nodeLeft(from.column) + kNodeWidth,
                     std::string(kColumnSpacing - kNodeWidth, style), color);
    } else {  // vertical: `from` is the upper node
        const char style = link.cut ? 'x' : link.usable ? '|' : ':';
        canvas.write(nodeLine(from.row) + 1, nodeMiddle(from.column), std::string(1, style), color);
    }
}

std::vector<std::string> drawMap(const SimulationSnapshot& snapshot) {
    int lastRow = 0;
    for (const NodeSnapshot& node : snapshot.nodes) lastRow = std::max(lastRow, node.row);
    Canvas canvas(nodeLine(lastRow) + 1, kDashboardWidth);

    canvas.write(0, kMapLeft, withLabel("[" + std::string(kMapWidth - 2, '=') + "]", " GATEWAY "), Color::Default);
    if (snapshot.partitioned) {
        const int line = nodeLine(0) + 1;
        canvas.write(line, kMapLeft - 4, std::string(kMapWidth + 8, '~'), Color::Red);
        canvas.write(line, kMapLeft + kMapWidth + 5, "PARTITION", Color::Red);
    }
    for (const LinkSnapshot& link : snapshot.links) drawLink(canvas, snapshot, link);
    for (const NodeSnapshot& node : snapshot.nodes) {
        canvas.write(nodeLine(node.row), nodeLeft(node.column), "[ NODE " + std::to_string(node.id) + " ]",
                     colorOf(node));
    }
    return canvas.lines();
}

// ---- Node table -----------------------------------------------------------------------

// Column widths, shared by the header and the rows so that they always line up.
constexpr std::size_t kIdColumn = 6;
constexpr std::size_t kStateColumn = 14;
constexpr std::size_t kSpeedColumn = 13;
constexpr std::size_t kBarWidth = 20;
constexpr std::size_t kQueueCountColumn = 9;
constexpr std::size_t kNumberColumn = 12;

std::string_view stateOf(const NodeSnapshot& node) {
    if (!node.up) return "DOWN";
    return node.reachable ? "UP" : "UNREACHABLE";
}

std::string queueBar(const NodeSnapshot& node) {
    const std::size_t capacity = std::max<std::size_t>(node.queueCapacity, 1);
    // Round up, so that even a single queued request shows.
    const std::size_t filled = std::min(kBarWidth, (node.queueLength * kBarWidth + capacity - 1) / capacity);
    const double load = static_cast<double>(node.queueLength) / static_cast<double>(capacity);
    const Color color = load < 0.5 ? Color::Green : load < 0.9 ? Color::Yellow : Color::Red;
    return "[" + paint(std::string(filled, '#'), color) + paint(std::string(kBarWidth - filled, '.'), Color::Gray) + "]";
}

std::vector<std::string> drawNodeTable(const SimulationSnapshot& snapshot) {
    std::vector<std::string> lines{"  " + padRight("NODE", kIdColumn) + padRight("STATE", kStateColumn) +
                                   padRight("SPEED", kSpeedColumn) + padRight("QUEUE", kBarWidth + 2 + kQueueCountColumn) +
                                   padLeft("IN FLIGHT", kNumberColumn) + padLeft("PROCESSED", kNumberColumn)};
    for (const NodeSnapshot& node : snapshot.nodes) {
        const std::string queueCount = std::to_string(node.queueLength) + "/" + std::to_string(node.queueCapacity);
        lines.push_back("  " + padRight(std::to_string(node.id), kIdColumn) +
                        paint(padRight(std::string(stateOf(node)), kStateColumn), colorOf(node)) +
                        padRight(std::to_string(node.serviceTime.count()) + " ms/req", kSpeedColumn) +
                        queueBar(node) + padLeft(queueCount, kQueueCountColumn) +
                        padLeft(std::to_string(node.inFlight), kNumberColumn) +
                        padLeft(std::to_string(node.completed), kNumberColumn));
    }
    return lines;
}

// ---- Statistics, events and controls --------------------------------------------------

std::vector<std::string> drawStatistics(const SimulationSnapshot& snapshot) {
    const RequestCounters& counters = snapshot.counters;
    const auto active = std::ranges::count_if(snapshot.nodes, [](const NodeSnapshot& node) { return node.up; });
    const auto failed = std::ssize(snapshot.nodes) - active;

    // " LABEL      value" pairs; the first three lines have a second column on the right.
    const auto field = [](std::string_view label, const std::string& value) {
        return " " + padRight(std::string(label), 11) + value;
    };
    const auto twoColumns = [](const std::string& left, const std::string& right) {
        return padRight(left, 52) + right;
    };

    std::string traffic = std::to_string(snapshot.trafficRate) + " req/s";
    if (snapshot.paused) traffic += paint(" (paused)", Color::Yellow);

    std::string network = "normal";
    if (snapshot.slowNetwork) {
        network = paint("slow (+" + std::to_string(config::kSlowNetworkHopLatency.count()) + " ms/hop)", Color::Yellow);
    }
    if (snapshot.partitioned) network += paint(", partitioned", Color::Red);

    return {
        twoColumns(field("NODES", std::to_string(snapshot.nodes.size()) + " total, " + std::to_string(active) +
                                      " active, " + std::to_string(failed) + " failed"),
                   field("BALANCER", snapshot.balancer)),
        twoColumns(field("THROUGHPUT", std::to_string(std::lround(snapshot.throughput)) + " req/s"),
                   field("TRAFFIC", traffic)),
        twoColumns(field("LATENCY", formatMs(snapshot.averageLatencyMs) + " avg, " +
                                        formatMs(snapshot.maxLatencyMs) + " max"),
                   field("NETWORK", network)),
        field("REQUESTS", std::to_string(counters.sent) + " sent, " + std::to_string(counters.completed) +
                              " completed, " + std::to_string(counters.inFlight()) + " in flight"),
        field("DROPPED", std::to_string(counters.dropped()) + " total: " + std::to_string(counters.droppedNodeDown) +
                             " node down, " + std::to_string(counters.droppedUnreachable) + " unreachable, " +
                             std::to_string(counters.droppedOverloaded) + " overloaded"),
    };
}

std::vector<std::string> drawEvents(const SimulationSnapshot& snapshot) {
    std::vector<std::string> lines;
    for (std::size_t i = 0; i < snapshot.events.size(); ++i) {
        const bool newest = i + 1 == snapshot.events.size();
        lines.push_back(paint(" " + snapshot.events[i], newest ? Color::Default : Color::Gray));
    }
    lines.resize(config::kEventLogSize);  // keep the layout steady while the log fills up
    return lines;
}

std::vector<std::string> drawControls() {
    const auto key = [](std::string_view keys, std::string_view action) {
        return paint("[" + std::string(keys) + "]", Color::Cyan) + " " + std::string(action);
    };
    return {
        " " + key("1-9", "crash/restart") + "  " + key("A", "add node") + "  " + key("K", "kill random") + "  " +
            key("R", "restart all") + "  " + key("X", "reset") + "  " + key("Q", "quit"),
        " " + key("T", "traffic spike") + "  " + key("L", "balancer") + "  " + key("N", "partition") + "  " +
            key("D", "latency") + "  " + key("P", "pause") + "  " + key("+/-", "rate"),
    };
}

}  // namespace

std::string renderDashboard(const SimulationSnapshot& snapshot) {
    const std::vector<std::vector<std::string>> sections = {
        drawMap(snapshot), drawNodeTable(snapshot), drawStatistics(snapshot), drawEvents(snapshot), drawControls(),
    };
    const std::string separator = paint(std::string(kDashboardWidth, '-'), Color::Gray);

    std::string frame = withLabel(std::string(kDashboardWidth, '='), " DISTRIBUTED NETWORK LAB ") + '\n';
    for (std::size_t i = 0; i < sections.size(); ++i) {
        if (i > 0) frame += separator + '\n';
        for (const std::string& line : sections[i]) frame += line + '\n';
    }
    return frame;
}

}  // namespace netlab
