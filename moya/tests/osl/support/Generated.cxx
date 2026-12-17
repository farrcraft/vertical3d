/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/tests/osl/support/Generated.h>

#include <moya/libmoya/Executable.h>

#include <MaterialXFormat/File.h>
#include <MaterialXFormat/Util.h>
#include <MaterialXGenOsl/OslShaderGenerator.h>
#include <MaterialXGenShader/GenContext.h>
#include <MaterialXGenShader/Shader.h>
#include <MaterialXGenShader/ShaderGraph.h>

#include <fstream>
#include <ios>
#include <string>

#include <boost/filesystem/operations.hpp>

namespace v3d::moya::tracing::osl {

namespace mx = MaterialX;

const mx::DocumentPtr & libraries() {
    static const mx::DocumentPtr out = [] {
        const mx::FilePath directory(V3D_MOYA_MATERIALX_LIBRARIES);
        mx::DocumentPtr read = mx::createDocument();
        mx::loadLibraries({ "libraries" }, mx::FileSearchPath(directory.getParentPath()), read);
        return read;
    }();
    return out;
}

Generated generated(const mx::NodeDefPtr & definition, bool surface) {
    const mx::FilePath directory(V3D_MOYA_MATERIALX_LIBRARIES);
    static const mx::ShaderGeneratorPtr generator = [] {
        mx::ShaderGeneratorPtr made = mx::OslShaderGenerator::create();
        made->registerTypeDefs(libraries());
        return made;
    }();
    mx::GenContext context(generator);
    context.registerSourceCodeSearchPath(mx::FileSearchPath(directory.getParentPath()));
    context.registerSourceCodeSearchPath(mx::FileSearchPath(directory / "stdlib" / "genosl" / "include"));
    context.getOptions().addUpstreamDependencies = false;
    context.getOptions().fileTextureVerticalFlip = false;
    context.getOptions().oslImplicitSurfaceShaderConversion = surface;
    context.getOptions().oslConnectCiWrapper = surface;

    const mx::DocumentPtr document = mx::createDocument();
    document->importLibrary(libraries());
    const mx::NodePtr node = document->addNodeGraph("tested")->addNodeInstance(definition, definition->getName() + "_node");
    const mx::ShaderPtr shader = generator->generate(node->getName(), node, context);

    Generated out;
    const boost::filesystem::path directoryOut = v3d::moya::runtimeDirectory() / "data_out" / "materialx_osl";
    boost::filesystem::create_directories(directoryOut);
    out.file = directoryOut / (node->getName() + ".osl");
    std::ofstream(out.file.string(), std::ios::binary) << shader->getSourceCode();

    const mx::ShaderGraph & graph = shader->getGraph();
    for (const mx::ShaderGraphInputSocket * socket : graph.getInputSockets()) {
        out.parameters[socket->getName()] = socket->getVariable();
    }
    if (graph.getOutputSockets().size() == 1U) {
        out.output = graph.getOutputSockets().front()->getVariable();
    }
    return out;
}

};  // namespace v3d::moya::tracing::osl
