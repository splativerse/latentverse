#include "../checks.h"
#include "../sample.h"
#include "family.h"
using namespace checks;

int main() {
    Module m = family();
    const Kinds person = m.kinds.front().bit;
    m.attach({4, "guest"}, person | 2);
    m.rules.push_back({m.there, "", 4, "named", [](Ask&) { return 1.; }});
    m.rules.push_back({m.order, "year", 4, "named", [](Ask&) { return 0.; }});
    const auto data = fromLines(m, R"({"id":"guest1","kind":"guest"})");
    Graph g(m, 1, data.statements);
    check(g.find("guest1") && g.find("guest1")->kind == 4 && !g.find("guest2"), "explicit growth");
    check(g.there(*g.find("guest1")) && asLines(g).find("guest1") != std::string::npos, "named child lost");
    Providers p;
    int calls = 0;
    p.add({"test.x", "m", person, [&](Sample& s, Entry&) { ++calls; return s.point.metres[0]; }});
    p.add({"other.twice", "m", person, [](Sample& s, Entry& e) {
        return 2 * s.get(e.id, "test.x").number;
    }});
    p.add({"other.radius", "m", person, [](Sample& s, Entry&) { return s.point.radius; }, true});
    p.add({"test.empty", "", person, [](Sample&, Entry&) { return Value::nothing("not measured"); }});
    p.add({"test.area", "m", person, [](Sample& s, Entry&) {
        Observation out = 0.;
        out.uncertainty = 0.;
        out.resolutionM = s.point.resolutionM;
        out.validity = "uniform field";
        return out;
    }, true, true, "1", "mean"});
    p.add({"test.loop", "", person, [](Sample& s, Entry& e) { return s.get(e.id, "test.loop"); }});
    const auto refuses = [](auto f) {
        try { f(); } catch (const std::logic_error&) { return true; }
        return false;
    };
    const auto collision = fromLines(m, R"({"id":"c1","parent":"c2","kind":"guest"})");
    check(refuses([&]{ Graph invalid(m, 1, collision.statements); }), "renamed generated child");
    auto visits = m;
    visits.rules.push_back({"visits", "", 4, "test reference", [](Ask&) { return Value::nothing("no visit"); }, {}, {}, person});
    const auto visit = [&](const char* text) {
        auto input = fromLines(visits, text);
        Graph graph(visits, 1, input.statements);
        return pathOf(graph, "guest1");
    };
    check(visit(R"({"id":"guest1","kind":"guest","visits":"founder"})").find("visits") != std::string::npos, "lost reference");
    check(refuses([&]{ visit(R"({"id":"guest1","kind":"guest","visits":"guest1"})"); }), "wrong reference kind");
    check(refuses([&]{ visit(R"({"id":"guest1","kind":"guest","visits":"missing"})"); }), "dangling reference");
    auto other = family();
    check(refuses([&]{ other.attach({person, "duplicate"}, person); }), "duplicate bit");
    check(refuses([&]{ other.attach({4, "founder"}, person); }), "duplicate kind");
    check(refuses([&]{ other.attach({4, "guest"}, 8); }), "unknown parent");
    check(refuses([&]{ other.offer({4, "guest"}, person, "births", "c"); }), "prefix collision");
    check(refuses([&]{ other.offer({4, "guest"}, person, "missing", "guest"); }), "unknown count");
    int installed = 0;
    const auto count = [&](Module&) { ++installed; };
    using R = Requirement;
    for (const R& missing : std::vector<R>{{R::Node, "alien"}, {R::Edge, "child", "founder"},
            {R::Property, "child", "height", "m"}, {R::Property, "child", "born", "s"}})
        check(refuses([&]{ other.extend("guest", {missing}, count); }), "missing prerequisite");
    check(!installed && other.extensions.empty(), "invalid extension ran");
    check(refuses([&]{ other.extend("oops", {}, [](Module& copy) { copy.rules.push_back(copy.rules.front()); }); })
        && other.rules.size() == family().rules.size() && other.extensions.empty(), "partial registration");
    const std::vector<R> required{{R::Capability, "engine", "shape"}, {R::Capability, "engine", "physics"}};
    auto host = family();
    check(refuses([&]{ host.extend("moving", required, count); }), "missing engine");
    host.registerCapabilities("engine", {{"shape", {}}});
    check(refuses([&]{ host.extend("moving", required, count); }), "missing simulation");
    check(!installed && host.extensions.empty(), "ran without required capabilities");
    host = family();
    host.registerCapabilities("engine", {{"shape", {}}, {"physics", {}}});
    host.extend("moving", required, count);
    check(installed == 1, "engine requirements satisfied");
    auto partial = family();
    partial.registerCapabilities("engine", {{"shape", {"centre","scale","tint"}}, {"physics", {"spin"}}});
    check(partial.supports("engine", "shape", {"scale","centre"}) &&
          !partial.supports("engine", "shape", {"centre","spin"}), "fields belong to their own form");
    check(refuses([&] { partial.extend("motion", {{R::Capability,"engine","shape",{},{"spin"}}}, count); })
          && installed == 1 && partial.extensions.empty(), "missing field blocked before installation");
    partial.extend("resize", {{R::Capability,"engine","shape",{},{"centre","scale"}}}, count);
    check(installed == 2 && schemaOf(partial).find(R"("fields":["centre","scale"])") != std::string::npos,
          "export the required subset independently of advertised fields");
    installed = 0;
    other.extend("guest", {{R::Node, "founder"}, {R::Edge, "founder", "child"}, {R::Property, "child", "born", "year"}}, count);
    check(installed == 1 && refuses([&]{ other.extend("guest", {}, count); }), "installed twice");
    const auto id = g.root().id;
    Sample a(g, p, {id, {3, 0, 0}});
    check(a.get(id, "other.twice").number == 6 && a.get(id, "test.x").number == 3 && calls == 1, "one request, one evaluation");
    check(!a.get(id, "absent.x").is(), "no provider");
    check(a.inspect(id, "absent.x").status == Status::Missing &&
          a.inspect(id, "test.empty").status == Status::Unknown &&
          a.inspect("guest1", "test.x").status == Status::Inapplicable, "distinct unavailable observations");
    Sample patch(g, p, {id, {}, 0, 100, 2, "local", "1"});
    const auto& area = patch.inspect(id, "test.area");
    check(area.status == Status::Available && area.value.number == 0 && area.uncertainty == 0 &&
          area.resolutionM == 2 && patch.point.radius == 100 && patch.point.revision == "1", "zero and footprint");
    check(patch.inspect(id, "other.radius").status == Status::Unsupported, "unsupported resolution");
    check(refuses([&] { Sample bad(g,p,{id,{},0,0,-1}); }), "invalid resolution");
    check(refuses([&] { Sample bad(g,p,{id,{},0,0,{},"local"}); }), "incomplete reference");
    check(refuses([&]{ p.add(*p.find("test.x")); }), "duplicate name");
    check(refuses([&]{ a.get(id, "test.loop"); }), "cycle");
    check(refuses([&]{ Sample invalid(g, p, {"missing"}); }), "missing frame");
    check(refuses([&]{ Sample invalid(g, p, {id, {}, 0, -1}); }), "negative footprint");
    Sample b(g, p, {id, {}, 1, 4});
    check(!b.get(id, "test.x").is() && b.get(id, "other.radius").number == 4, "point-only provider");
    Sample c(g, p, {id, {7, 0, 0}});
    check(c.get(id, "test.x").number == 7 && calls == 2, "no reuse across points");
    {
        int version=0;
        Providers rules;
        rules.add({"test.variable","m",person,[&](Sample&,Entry&) { return double(version); }});
        rules.add({"test.partial","m",person,[](Sample&,Entry&) { return std::vector<double>{1,NAN}; }});
        SampleAudit audit(g,2,1);
        Sample first(g,rules,{id});
        first.get(id,"test.variable");
        ++version;
        check(first.get(id,"test.variable").number==0,"observer changed cached answer");
        check(Sample(g,rules,{id}).get(id,"test.variable").number==1,"changed answer refused");
        Sample(g,rules,{id}).get(id,"test.variable");
        ++version;
        Sample(g,rules,{id,{},1}).get(id,"test.variable");
        Sample(g,rules,{id,{1,0,0}}).get(id,"test.variable");
        Sample(g,rules,{id}).get(id,"test.variable");
        check(audit.evaluations==6 && audit.cacheHits==1 && audit.repeated==3 &&
              audit.changed==2 && audit.untracked==1,"bounded observation counts");
        check(audit.examples.size()==1 && audit.examples[0].before.value.number==0 &&
              audit.examples[0].after.value.number==1,"changed observation evidence");
        {
            SampleAudit nested(g);
            Sample(g,rules,{id}).get(id,"test.variable");
            Sample(g,rules,{id}).get(id,"test.partial");
            Sample(g,rules,{id}).get(id,"test.partial");
            check(nested.evaluations==3 && nested.repeated==1 && !nested.changed,"nested or partial answer");
        }
        Sample(g,rules,{id}).get(id,"test.variable");
        check(audit.repeated==4 && audit.changed==2,"outer observer lost");
    }
    return bad != 0;
}
