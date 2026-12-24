/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/material/Library.h>

#include <api/material/materialx/Libraries.h>
#include <api/type/Failure.h>
#include <moya/libmoya/Executable.h>
#include <moya/libmoya/material/internal/Definitions.h>
#include <moya/libmoya/material/internal/HairGraphs.h>
#include <moya/libmoya/material/internal/ri/Surfaces.h>
#include <MaterialXCore/Definition.h>
#include <MaterialXCore/Document.h>
#include <MaterialXCore/Node.h>
#include <MaterialXFormat/XmlIo.h>

#include <expected>
#include <string>
#include <utility>

#include <boost/filesystem/path.hpp>
#include <boost/make_shared.hpp>

namespace v3d::moya::material {

namespace {

namespace mx = MaterialX;

mx::NodeDefPtr nodeDef(const internal::Definitions & definitions, const std::string & name) {
    return definitions.get()->getNodeDef(name);
}

};  // namespace

Library::Library(boost::shared_ptr<const internal::Definitions> definitions) : definitions_(std::move(definitions)) {
}

std::expected<Library, v3d::type::Failure> Library::read(const boost::filesystem::path & directory) {
    // MaterialX's libraries, with the api's translations onto OpenPBR of UsdPreviewSurface and
    // glTF PBR
    const std::expected<mx::DocumentPtr, v3d::type::Failure> read = v3d::material::materialx::readLibraries(directory);
    if (!read) {
        return std::unexpected(read.error());
    }
    const mx::DocumentPtr & document = *read;
    // RI's built-in surfaces and their translations onto OpenPBR, which are moya's own
    const mx::DocumentPtr surfaces = mx::createDocument();
    mx::readFromXmlString(surfaces, "<?xml version=\"1.0\"?>\n<materialx version=\"1.39\">\n" + internal::ri::riSurfaces() + "</materialx>\n");
    document->importLibrary(surfaces);
    // moya's graphs of the nodes that give a hair's parameters, which MaterialX implements only
    // in its shader generators
    const mx::DocumentPtr hair = mx::createDocument();
    mx::readFromXmlString(hair, internal::hairGraphs());
    document->importLibrary(hair);
    return Library(boost::make_shared<const internal::Definitions>(document));
}

const std::expected<Library, v3d::type::Failure> & Library::installed() {
    static const std::expected<Library, v3d::type::Failure> library = read(runtimeDirectory() / kDirectory);
    return library;
}

bool Library::defines(const std::string & definition) const {
    return nodeDef(*definitions_, definition) != nullptr;
}

std::string Library::type(const std::string & definition) const {
    const mx::NodeDefPtr def = nodeDef(*definitions_, definition);
    return def ? def->getType() : std::string();
}

std::string Library::version(const std::string & definition) const {
    const mx::NodeDefPtr def = nodeDef(*definitions_, definition);
    return def ? def->getVersionString() : std::string();
}

std::string Library::graph(const std::string & definition) const {
    const mx::NodeDefPtr def = nodeDef(*definitions_, definition);
    if (!def) {
        return {};
    }
    // MaterialX resolves an implementation element that names a graph to the graph itself, so
    // anything else is implemented in code
    const mx::InterfaceElementPtr implementation = def->getImplementation();
    return implementation && implementation->isA<mx::NodeGraph>() ? implementation->getName() : std::string();
}

};  // namespace v3d::moya::material
