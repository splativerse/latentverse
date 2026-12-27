#include "scene.h"
#include <iostream>
#include <iterator>
#include <sstream>
#include <stdexcept>

namespace graph {

void attachScenes(Module& m, Kinds scene, Kinds parents, const std::string& orderUnit) {
    m.attach({scene, "scene"}, parents | scene);
    const auto hidden = [](Graph&, Entry&) { return false; };
    m.rules.push_back({m.there, "", scene, "named scene", [](Ask&) { return 1.; }, hidden});
    m.rules.push_back({m.order, orderUnit, scene, "named scenes sort together", [](Ask&) { return 0.; }, hidden});
    for (const std::string key : {"asset", "generator", "x", "y", "z"}) {
        const bool coordinate = key == "x" || key == "y" || key == "z";
        m.rules.push_back({key, coordinate ? "m" : "", scene, "declared by the scene",
                           [](Ask&) { return Value::nothing("unspecified"); },
                           [key](Graph&, Entry& e) { return e.stated.count(key) != 0; }});
    }
}

Module sceneGraph() {
    Module m;
    m.program = "scene";
    m.root = "world";
    m.kinds = {{1, "frame"}};
    m.there = "present";
    m.order = "order";
    attachScenes(m, 2, 1);
    return m;
}

const char* sceneSource(Graph& g, Entry& e) {
    const auto asset = e.stated.count("asset");
    const auto key = asset ? "asset" : "generator";
    const auto& source = g.get(e, key);
    if (asset == e.stated.count("generator") || !source.isText || source.text.empty())
        throw std::invalid_argument(e.id + " needs one asset or generator id");
    constexpr auto letters = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ";
    if (source.text.find_first_of(letters) != 0 ||
        source.text.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_./-") != std::string::npos ||
        source.text.find("..") != std::string::npos)
        throw std::invalid_argument(e.id + " has an invalid source id");
    return key;
}

Module::Forms readForms(const char* text) {
    Module::Forms forms;
    std::istringstream input(text);
    for (std::string line; std::getline(input, line);) {
        std::istringstream words(line);
        std::string form;
        if (!(words >> form)) continue;
        if (!forms.emplace(form, std::vector<std::string>{}).second)
            throw std::invalid_argument("duplicate form " + form);
        for (std::string field; words >> field;) forms.at(form).push_back(field);
    }
    return forms;
}

namespace {
void local(Graph& g, Entry& e) {
    for (auto p = &e; p->parent; p = p->parent) {
        if (!g.there(*p)) throw std::invalid_argument("absent scene " + p->id);
        if (g.module.kind(p->kind).name != "scene") continue;
        sceneSource(g, *p);
        const auto& stated = p->stated;
        if (!stated.count("x") && !stated.count("y") && !stated.count("z")) continue;
        for (auto axis : {"x", "y", "z"}) {
            const auto& v = g.get(*p, axis);
            if (!v.is() || v.isText || !std::isfinite(v.number))
                throw std::invalid_argument(p->id + " needs finite x, y and z");
        }
    }
}
} // namespace

int sceneCommand(Module m, int argc, char** argv, const Providers* providers, ValidateFrame validate) try {
    int i = 1;
    while (i + 2 < argc && std::string(argv[i]) == "--register") {
        m.registerCapabilities(argv[i+1], readForms(argv[i+2]));
        i += 3;
    }
    if (i + 1 == argc && std::string(argv[i]) == "--schema") {
        std::cout << schemaOf(m, providers);
        return 0;
    }
    const std::string action = i < argc ? argv[i] : "";
    if (i + 2 != argc || (action != "--resolve" && action != "--inspect" && action != "--path")) {
        std::cerr << m.program << " [--register PROVIDER FORMS] --schema | --resolve ID | --path ID | --inspect ID.NAME\n";
        return 2;
    }
    auto data = fromLines(m, {std::istreambuf_iterator<char>(std::cin), {}});
    if (!data.remarks.empty()) throw std::invalid_argument(data.remarks.front());
    Graph g(m, data.seed, std::move(data.statements), data.kept);
    const std::string id = argv[i+1];
    if (action == "--path") {
        std::cout << pathOf(g, id) << '\n';
        return 0;
    }
    if (action == "--inspect") {
        const auto dot = id.rfind('.');
        if (dot == std::string::npos) throw std::invalid_argument("use --inspect ID.NAME");
        std::cout << inspect(g, id.substr(0, dot), id.substr(dot + 1));
        return 0;
    }
    auto e = g.find(id);
    if (!e || m.kind(e->kind).name != "scene") throw std::invalid_argument("no scene " + id);
    if (validate) validate(g, id);
    else local(g, *e);
    const auto path = pathOf(g, id);
    auto source = inspect(g, id, sceneSource(g, *e));
    if (!source.empty() && source.back() == '\n') source.pop_back();
    std::cout << "{\"source\":" << source << ",\"path\":" << path << ",\"capabilities\":" << capabilitiesOf(m) << "}\n";
    return 0;
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
} // namespace graph
