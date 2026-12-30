/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "LatticeRows.h"

#include <api/brep/Index.h>
#include <api/ui/Immediate.h>
#include <vertical3d/src/command/lattice/Change.h>
#include <vertical3d/src/document/Counted.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/scene/item/Components.h>
#include <vertical3d/src/scene/item/lattice/Cage.h>
#include <vertical3d/src/scene/item/lattice/Lattice.h>
#include <vertical3d/src/scene/Scene.h>

#include <algorithm>
#include <cstddef>
#include <string>
#include <vector>

#include "Parts.h"

#include <boost/shared_ptr.hpp>

namespace v3d::editor::control::deform {

namespace {

using scene::item::lattice::Cage;
using scene::item::lattice::Lattice;

/**
 * The number of axes, and the letter each is called by.
 **/
constexpr int AXES = 3;
constexpr const char* LETTERS = "XYZ";

/**
 * What a list calls an interpolation.
 **/
std::string titleOf(scene::item::lattice::Interpolation interpolation) {
    return interpolation == scene::item::lattice::Interpolation::Trilinear ? "Trilinear" : "B-Spline";
}

};  // namespace

/**
 **/
LatticeRows::LatticeRows(const Parts& parts) :
    parts_(parts) {
}

/**
 **/
void LatticeRows::draw(v3d::ui::Immediate* ui, const boost::shared_ptr<Lattice>& lattice, const Numbers& numbers) const {
    counts(ui, lattice);
    interpolation(ui, lattice);
    points(ui, *lattice, numbers);
}

/**
 **/
void LatticeRows::counts(v3d::ui::Immediate* ui, const boost::shared_ptr<Lattice>& lattice) const {
    const scene::Curves curves = parts_.document->scene()->curves(lattice->id());
    const bool keyed = std::ranges::any_of(curves, [](const auto& driven) { return Cage::partAt(driven.first).has_value(); });
    std::vector<std::string> names;
    for (int count = Cage::LEAST; count <= Cage::MOST; count++) {
        names.push_back(std::to_string(count));
    }
    const scene::item::lattice::Counts now = lattice->cage().counts();
    ui->text("Points");
    ui->pushId("counts");
    if (keyed) {
        ui->beginDisabled();
    }
    const float share = (ui->rowWidth() - (static_cast<float>(AXES - 1) * ui->dressing().spacing)) / static_cast<float>(AXES);
    for (int axis = 0; axis < AXES; axis++) {
        if (axis > 0) {
            ui->sameLine();
        }
        ui->nextItemWidth(share);
        const std::size_t along = static_cast<std::size_t>(axis);
        int chosen = now[along] - Cage::LEAST;
        if (ui->combo(std::string(1, LETTERS[axis]), &chosen, names) && chosen + Cage::LEAST != now[along]) {
            scene::item::lattice::Counts wanted = now;
            wanted[along] = chosen + Cage::LEAST;
            parts_.settle();
            parts_.report(parts_.document->deform(command::lattice::resize(parts_.document->scene(), lattice, wanted)));
        }
    }
    if (keyed) {
        ui->endDisabled();
        ui->textWrapped("The points have keys, so their counts cannot change.");
    }
    ui->popId();
}

/**
 **/
void LatticeRows::interpolation(v3d::ui::Immediate* ui, const boost::shared_ptr<Lattice>& lattice) const {
    const auto& each = scene::item::lattice::INTERPOLATIONS;
    std::vector<std::string> names;
    int chosen = 0;
    for (const scene::item::lattice::Interpolation interpolation : each) {
        if (interpolation == lattice->cage().interpolation()) {
            chosen = static_cast<int>(names.size());
        }
        names.push_back(titleOf(interpolation));
    }
    if (ui->combo("Interpolation", &chosen, names) && chosen >= 0 && static_cast<std::size_t>(chosen) < each.size()) {
        const scene::item::lattice::Interpolation picked = each[static_cast<std::size_t>(chosen)];
        if (picked != lattice->cage().interpolation()) {
            parts_.settle();
            parts_.report(parts_.document->deform(command::lattice::interpolate(parts_.document->scene(), lattice, picked)));
        }
    }
}

/**
 **/
void LatticeRows::points(v3d::ui::Immediate* ui, const Lattice& lattice, const Numbers& numbers) const {
    std::vector<v3d::brep::Index> selected = parts_.document->scene()->components().of(lattice.id(), scene::item::Component::Vertex);
    std::erase_if(selected, [&lattice](v3d::brep::Index point) { return point >= lattice.cage().size(); });
    if (selected.size() > 1) {
        ui->textDisabled(document::counted(selected.size(), "point is", "points are") + " selected");
    } else if (!selected.empty()) {
        std::vector<std::string> paths;
        paths.reserve(AXES);
        for (int axis = 0; axis < AXES; axis++) {
            paths.push_back(Cage::path({ .point = selected.front(), .axis = axis }));
        }
        numbers(paths);
    }
}

};  // namespace v3d::editor::control::deform
