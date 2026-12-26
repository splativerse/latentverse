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
    p.add({"test.loop", "", person, [](Sample& s, Entry& e) { return s.get(e.id, "test.loop"); }});
    const auto refuses = [](auto f) {
        try { f(); } catch (const std::logic_error&) { return true; }
        return false;
    };
    const auto collision = fromLines(m, R"({"id":"c1","parent":"c2","kind":"guest"})");
    check(refuses([&]{ Graph invalid(m, 1, collision.statements); }), "renamed generated child");
    auto other = family();
    check(refuses([&]{ other.attach({person, "duplicate"}, person); }), "duplicate bit");
    check(refuses([&]{ other.attach({4, "founder"}, person); }), "duplicate kind");
    check(refuses([&]{ other.attach({4, "guest"}, 8); }), "unknown parent");
    check(refuses([&]{ other.offer({4, "guest"}, person, "births", "c"); }), "prefix collision");
    check(refuses([&]{ other.offer({4, "guest"}, person, "missing", "guest"); }), "unknown count");
    const auto id = g.root().id;
    Sample a(g, p, {id, {3, 0, 0}});
    check(a.get(id, "other.twice").number == 6 && a.get(id, "test.x").number == 3 && calls == 1, "one request, one evaluation");
    check(!a.get(id, "absent.x").is(), "no provider");
    check(refuses([&]{ p.add(*p.find("test.x")); }), "duplicate name");
    check(refuses([&]{ a.get(id, "test.loop"); }), "cycle");
    check(refuses([&]{ Sample invalid(g, p, {"missing"}); }), "missing frame");
    check(refuses([&]{ Sample invalid(g, p, {id, {}, 0, -1}); }), "negative footprint");
    Sample b(g, p, {id, {}, 1, 4});
    check(!b.get(id, "test.x").is() && b.get(id, "other.radius").number == 4, "point-only provider");
    Sample c(g, p, {id, {7, 0, 0}});
    check(c.get(id, "test.x").number == 7 && calls == 2, "no reuse across points");
    return bad != 0;
}
