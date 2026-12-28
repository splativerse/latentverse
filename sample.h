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
    std::optional<double> resolutionM = {}; // requested filter width, independent of footprint
    std::string reality = {}, revision = {}; // the host identifies the resolved graph
};

enum class Status { Available, Unknown, Missing, Inapplicable, Unsupported };
inline const char* nameOf(Status status) {
    switch (status) {
    case Status::Available: return "available";
    case Status::Unknown: return "unknown";
    case Status::Missing: return "missing";
    case Status::Inapplicable: return "inapplicable";
    case Status::Unsupported: return "unsupported";
    }
    throw std::logic_error("invalid observation status");
}

// Legacy value callbacks remain valid. A provider can also attach the
// actual spatial filter and an absolute uncertainty in its declared unit.
struct Observation {
    Value value;
    Status status;
    std::optional<double> resolutionM, uncertainty;
    std::string validity;

    Observation(Value v) : value(std::move(v)), status(value.is() ? Status::Available : Status::Unknown) {}
    Observation(double n) : Observation(Value(n)) {}
    Observation(const char* s) : Observation(Value(s)) {}
    Observation(std::string s) : Observation(Value(std::move(s))) {}
    Observation(std::vector<double> v) : Observation(Value(std::move(v))) {}

    static Observation absent(Status status, const std::string& reason) {
        if (status == Status::Available || reason.empty()) throw std::invalid_argument("invalid absence");
        Observation answer = Value::nothing(reason);
        answer.status = status;
        return answer;
    }
};

class Sample;
struct Provider {
    std::string name, unit;
    Kinds kinds;
    std::function<Observation(Sample&, Entry&)> evaluate;
    bool footprints = false;
    bool acceptsResolution = false;
    std::string revision = {}, method = {};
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
    std::map<std::pair<std::string, std::string>, std::optional<Observation>> results;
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
        if (point.resolutionM && (!std::isfinite(*point.resolutionM) || *point.resolutionM <= 0))
            throw std::invalid_argument("invalid spatial resolution");
        if (point.reality.empty() != point.revision.empty())
            throw std::invalid_argument("supply both reality and revision");
    }
    Sample(const Sample&) = delete;
    Sample(Graph&, Providers&&, Point) = delete;
    const Value& get(const std::string& id, const std::string& name) {
        return inspect(id, name).value;
    }
    const Observation& inspect(const std::string& id, const std::string& name) {
        const auto [it, fresh] = results.try_emplace({id, name});
        auto& result = it->second;
        if (!fresh) {
            if (!result) throw std::logic_error("provider cycle at " + id + "." + name);
            return *result;
        }
        try {
            Entry& target = require(id);
            const Provider* rule = providers.find(name);
            if (!rule) result = Observation::absent(Status::Missing, "no provider for " + id + "." + name);
            else if (!(rule->kinds & target.kind))
                result = Observation::absent(Status::Inapplicable, "no provider for " + id + "." + name);
            else if (point.radius && !rule->footprints)
                result = Observation::absent(Status::Unsupported, name + " requires a point");
            else if (point.resolutionM && !rule->acceptsResolution)
                result = Observation::absent(Status::Unsupported, name + " has no adjustable resolution");
            else result = rule->evaluate(*this, target);
            const auto res = result->resolutionM, error = result->uncertainty;
            if (result->value.is() != (result->status == Status::Available) ||
                (res && (!std::isfinite(*res) || *res <= 0)) ||
                (error && (!std::isfinite(*error) || *error < 0 || !result->value.is() || result->value.isText)))
                throw std::logic_error("invalid observation from " + name);
            return *result;
        } catch (...) {
            results.erase(it);
            throw;
        }
    }
};
} // namespace graph
