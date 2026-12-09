/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/engine/Application.h>
#include <api/engine/Main.h>

#include "Controller.h"

/**
 * The editor as a console program, which runs a script against a project with no window. A shell
 * waits for it and reads its exit status, and the journal is printed on its standard output.
 **/
int main(int argc, char* argv[]) {
    return v3d::engine::run<v3d::editor::Controller>(argc, argv, { .organization = "Vertical3D", .application = "Editor" },
        v3d::editor::Controller::Run::Headless);
}
