#pragma once
#include "graph.h"

namespace graph {
// A local scene can be used alone or attached to other kinds of frames.
Module sceneGraph();
void attachScenes(Module& module, Kinds scene, Kinds parents, const std::string& orderUnit = {});
const char* sceneSource(Graph& graph, Entry& scene);
using ValidateFrame = void (*)(Graph&, const std::string&);
int sceneCommand(Module module, int argc, char** argv, const Providers* providers = nullptr,
                 ValidateFrame validate = nullptr);
} // namespace graph
