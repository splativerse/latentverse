// Optional properties at one point. No point or result becomes a stored entry.
#pragma once
#include "graph.h"
#include <array>
#include <optional>
#include <stdexcept>
#include <utility>

namespace graph {
struct Point {
    std::string frame;
    std::array<double, 3> metres{};
    double seconds = 0, radius = 0; // seconds from the module epoch, footprint radius in metres
};

class Sample;
struct Provider {
    std::string name, unit;
    Kinds kinds;
    std::function<Value(Sample&, Entry&)> evaluate;
    bool footprints = false;
};

class Providers {
    std::map<std::string, Provider> rules;
public:
    const auto& registered() const { return rules; }
    void add(Provider rule) {
        const auto name = rule.name;
        const auto dot = name.find('.');
        if (!dot || dot == std::string::npos || dot + 1 == name.size() || !rule.kinds || !rule.evaluate)
            throw std::invalid_argument("invalid provider " + name);
        if (!rules.emplace(name, std::move(rule)).second)
            throw std::invalid_argument("duplicate provider " + name);
    }
    const Provider* find(const std::string& name) const {
        const auto it = rules.find(name);
        return it == rules.end() ? nullptr : &it->second;
    }
};

// One immutable request, many targets. A dependency always sees this same point.
// Finish registration first. The graph and the registry must outlive the request.
class Sample {
    const Providers& providers;
    // A present key with no value marks a callback on the current stack.
    std::map<std::pair<std::string, std::string>, std::optional<Value>> results;
    Entry& require(const std::string& id) {
        Entry* e = graph.find(id);
        if (!e) throw std::invalid_argument("unknown entry " + id);
        for (Entry* p = e; p; p = p->parent)
            if (!graph.there(*p)) throw std::invalid_argument("absent entry " + p->id);
        return *e;
    }
public:
    Graph& graph;
    const Point point;
    Entry& frame;
    Sample(Graph& g, const Providers& rules, Point at)
        : providers(rules), graph(g), point(std::move(at)), frame(require(point.frame)) {
        for (double x : point.metres) if (!std::isfinite(x)) throw std::invalid_argument("invalid position");
        if (!std::isfinite(point.seconds) || !std::isfinite(point.radius) || point.radius < 0)
            throw std::invalid_argument("invalid time or footprint");
    }
    Sample(const Sample&) = delete;
    Sample(Graph&, Providers&&, Point) = delete;
    const Value& get(const std::string& id, const std::string& name) {
        const auto [it, fresh] = results.try_emplace({id, name});
        auto& result = it->second;
        if (!fresh) {
            if (!result) throw std::logic_error("provider cycle at " + id + "." + name);
            return *result;
        }
        try {
            Entry& target = require(id);
            const Provider* rule = providers.find(name);
            if (!rule || !(rule->kinds & target.kind)) result = Value::nothing("no provider for " + id + "." + name);
            else if (point.radius && !rule->footprints) result = Value::nothing(name + " requires a point");
            else result = rule->evaluate(*this, target);
            return *result;
        } catch (...) {
            results.erase(it);
            throw;
        }
    }
};
} // namespace graph
