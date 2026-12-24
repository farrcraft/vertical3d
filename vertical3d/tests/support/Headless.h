/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/document/Document.h>

#include <string>

#include <boost/filesystem/path.hpp>
#include <boost/shared_ptr.hpp>

/**
 * The editor run headless in the suite's own process, on a project in the temporary directory.
 **/
namespace v3d::editor::headless {

/**
 * A directory in the temporary directory, removed before and after the test, holding a script
 * and the project a headless run works on.
 **/
class Scratch final {
 public:
    explicit Scratch(const std::string& name);
    ~Scratch();

    Scratch(const Scratch&) = delete;
    Scratch& operator=(const Scratch&) = delete;

    /**
     * Write the script a run is given.
     * @return its path
     **/
    boost::filesystem::path script(const std::string& source) const;

    /**
     * @return the directory of the project a run works on
     **/
    boost::filesystem::path project() const;

 private:
    boost::filesystem::path path_;
};

/**
 * What a headless run in the suite's own process did.
 **/
struct Ran final {
    // whether the run did all it was asked, which a run of the program gives as its exit status
    bool succeeded = false;
    // what it printed on the standard output, which is the journal
    std::string printed;
};

/**
 * Run the editor headless in the suite's own process, as the headless program runs it where the
 * build puts it, so its batch runs the moya.exe beside it. What the run prints is caught.
 **/
Ran headlessHere(const boost::filesystem::path& script, const boost::filesystem::path& project);

/**
 * Run the robot example on a new project that holds the texture set it reads.
 **/
Ran robotIn(const boost::filesystem::path& project);

/**
 * Read a project a run saved.
 **/
boost::shared_ptr<v3d::editor::document::Document> saved(const boost::filesystem::path& project);

};  // namespace v3d::editor::headless
