// Optional properties at one point. No point or result becomes a stored entry.
#pragma once
#include "graph.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include <stdexcept>
#include <utility>
#include <tuple>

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

// Optional on one thread and graph for a bounded operation. This observes
// independent queries without retaining provider objects or changing caches.
#define LATENTVERSE_SAMPLE_AUDIT 1
class SampleAudit {
    friend class Sample;
    inline static thread_local SampleAudit* active = nullptr;
    SampleAudit* previous;
    const Graph& graph;
    using Key = std::tuple<std::string,std::string,std::string,std::string,std::string,
                           std::array<double,3>,double,double,std::optional<double>>;
    struct Seen {
        Observation observation;
        std::string unit, revision;
    };
    std::map<Key,Seen> values;
    const size_t limit;
    const size_t exampleLimit;
    static bool sameAnswer(const Value& a,const Value& b) {
        // Missing components in numeric vectors can be represented by NaN.
        auto equal=[](double x,double y) { return x==y || (std::isnan(x) && std::isnan(y)); };
        return a.isText==b.isText && a.beside==b.beside && a.origin==b.origin &&
            a.none==b.none && a.note==b.note && a.text==b.text && equal(a.number,b.number) &&
            std::equal(a.list.begin(),a.list.end(),b.list.begin(),b.list.end(),equal);
    }
    void record(const Point& p, const std::string& id, const Provider& rule, const Observation& result) {
        ++evaluations;
        Key key{id,rule.name,p.reality,p.revision,p.frame,p.metres,p.seconds,p.radius,p.resolutionM};
        auto it=values.find(key);
        if (it==values.end() && values.size()>=limit) { ++untracked; return; }
        Seen now{result,rule.unit,rule.revision};
        now.observation.value.whole.reset();
        if (it==values.end()) {
            values.emplace(std::move(key),std::move(now));
            return;
        }
        const auto& before=it->second;
        const auto& a=before.observation;
        ++repeated;
        if (before.unit==rule.unit && before.revision==rule.revision &&
            a.status==result.status && a.resolutionM==result.resolutionM &&
            a.uncertainty==result.uncertainty && a.validity==result.validity &&
            sameAnswer(a.value,result.value)) return;
        ++changed;
        if (examples.size()<exampleLimit)
            examples.push_back({p,id,rule.name,before.revision,rule.revision,before.unit,rule.unit,a,now.observation});
        it->second=std::move(now);
    }
public:
    struct Change {
        Point point;
        std::string id, provider, beforeRevision, afterRevision, beforeUnit, afterUnit;
        Observation before, after;
    };
    size_t evaluations=0, cacheHits=0, repeated=0, changed=0, untracked=0;
    std::vector<Change> examples;
    explicit SampleAudit(const Graph& g,size_t keys=4096,size_t changes=16)
        : previous(active),graph(g),limit(keys),exampleLimit(changes) { active=this; }
    ~SampleAudit() { active=previous; }
    SampleAudit(const SampleAudit&)=delete;
    SampleAudit& operator=(const SampleAudit&)=delete;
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
        auto* audit = SampleAudit::active;
        if (audit && &audit->graph != &graph) audit = nullptr;
        const auto [it, fresh] = results.try_emplace({id, name});
        auto& result = it->second;
        if (!fresh) {
            if (!result) throw std::logic_error("provider cycle at " + id + "." + name);
            if (audit) ++audit->cacheHits;
            return *result;
        }
        try {
            Entry& target = require(id);
            const Provider* rule = providers.find(name);
            bool evaluated = false;
            if (!rule) result = Observation::absent(Status::Missing, "no provider for " + id + "." + name);
            else if (!(rule->kinds & target.kind))
                result = Observation::absent(Status::Inapplicable, "no provider for " + id + "." + name);
            else if (point.radius && !rule->footprints)
                result = Observation::absent(Status::Unsupported, name + " requires a point");
            else if (point.resolutionM && !rule->acceptsResolution)
                result = Observation::absent(Status::Unsupported, name + " has no adjustable resolution");
            else { result = rule->evaluate(*this, target); evaluated = true; }
            const auto res = result->resolutionM, error = result->uncertainty;
            if (result->value.is() != (result->status == Status::Available) ||
                (res && (!std::isfinite(*res) || *res <= 0)) ||
                (error && (!std::isfinite(*error) || *error < 0 || !result->value.is() || result->value.isText)))
                throw std::logic_error("invalid observation from " + name);
            if (audit && evaluated) audit->record(point,id,*rule,*result);
            return *result;
        } catch (...) {
            results.erase(it);
            throw;
        }
    }
};
} // namespace graph
