/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/camera/Profile.h>
#include <moya/libmoya/film/Snapshot.h>
#include <vertical3d/src/document/Document.h>

#include <string>
#include <vector>

#include <boost/filesystem/path.hpp>
#include <boost/shared_ptr.hpp>
#include <glm/vec2.hpp>

namespace v3d::editor::test {

/** The size of the pictures the cases of an example's renders make. **/
constexpr glm::uvec2 FRAMED_SIZE(48U, 36U);

/**
 * How many standard errors two renders of one scene may lie apart, as moya's own suites allow.
 **/
constexpr float ALLOWED = 5.0F;

/**
 * An example's saved project on one frame, seen by the camera the example calls Shot, and each way
 * the editor has it rendered.
 **/
class Framed final {
 public:
    /**
     * @param project the directory of the project
     * @param name what the files the exports write are called
     **/
    Framed(const boost::filesystem::path& project, const std::string& name, int frame);

    const boost::shared_ptr<document::Document>& document() const noexcept;

    v3d::type::camera::Profile shot() const;

    /** Render the frame as the editor's view gives it to moya. **/
    v3d::moya::film::Snapshot viewed() const;

    /**
     * Export the frame as RIB.
     * @return the file
     **/
    boost::filesystem::path rib() const;

    /**
     * Render the frame by moya.exe, through Hydra, from the scene's USD export.
     *
     * @param over prims to lay over the export's, in USD's text form
     **/
    v3d::moya::film::Snapshot staged(const std::string& over = "") const;

 private:
    boost::filesystem::path project_;
    std::string name_;
    int frame_;
    boost::shared_ptr<document::Document> document_;
};

/** Render a RIB file as moya's client reads it. **/
v3d::moya::film::Snapshot renderedRib(const boost::filesystem::path& file);

/**
 * Render a file by moya.exe. The picture is read from the checkpoint the render leaves, since that
 * holds each pixel's error and a picture's file does not.
 **/
v3d::moya::film::Snapshot renderedBy(const boost::filesystem::path& file, const std::vector<std::string>& more = {});

/** How far apart two renders' means lie, in standard errors. **/
float meansApart(const v3d::moya::film::Snapshot& one, const v3d::moya::film::Snapshot& other);

/** Check that two renders agree at every pixel, and in the mean of the picture. **/
void checkAlike(const v3d::moya::film::Snapshot& one, const v3d::moya::film::Snapshot& other);

};  // namespace v3d::editor::test
