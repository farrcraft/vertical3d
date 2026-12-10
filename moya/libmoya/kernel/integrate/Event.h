/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/kernel/bsdf/Lobe.h>
#include <moya/libmoya/kernel/bsdf/Sample.h>
#include <moya/libmoya/kernel/Constants.h>
#include <moya/libmoya/kernel/light/Light.h>
#include <moya/libmoya/kernel/Qualifiers.h>

#include <cstdint>

namespace v3d::moya::kernel::integrate {

/**
 * What happens at one vertex of a path, as OSL's light path expressions name it. A path starts at
 * the camera (C), and scatters by a reflection (R), a transmission (T) or at a point in a medium
 * (V). It gathers the light of a light (L) or of an emitting object (O).
 **/
enum class EventType : std::uint8_t {
    Camera,
    Reflection,
    Transmission,
    Volume,
    Light,
    Object
};

/**
 * How a reflection or a transmission scatters, as OSL's light path expressions name it: diffuse
 * (D), glossy (G) or singular (S). An event that does not scatter has none, and so does an event
 * in a medium, which is told apart by its type alone.
 **/
enum class Scattering : std::uint8_t {
    None,
    Diffuse,
    Glossy,
    Singular
};

/**
 * One event of a path: its type, how it scatters, and its label. A light's label is the place of
 * its light group's name among the render's labels, and a reflection's or a transmission's the
 * place of its closure's label. Every other event's is kNoLabel.
 **/
struct Event {
    EventType type { EventType::Camera };
    Scattering scattering { Scattering::None };
    std::uint32_t label { kNoLabel };
};

/**
 * The symbols a light path expression's automaton reads, one for each event. The camera comes
 * first, then a reflection and a transmission of each scattering, diffuse, glossy and singular,
 * then an event in a medium, then an object, then a light in no group. These carry no label.
 *
 * Each label's symbols follow those, kLabelSymbols to a label from kLabelled. They are laid out as
 * the first kLabelSymbols are, with the label's light in the camera's place.
 **/
inline constexpr std::uint32_t kCameraSymbol = 0;
inline constexpr std::uint32_t kReflectionSymbol = 1;
inline constexpr std::uint32_t kTransmissionSymbol = 4;
inline constexpr std::uint32_t kVolumeSymbol = 7;
inline constexpr std::uint32_t kObjectSymbol = 8;
inline constexpr std::uint32_t kLightSymbol = 9;
inline constexpr std::uint32_t kLabelled = 10;
inline constexpr std::uint32_t kLabelSymbols = kVolumeSymbol;

/**
 * The event of a bounce of a lobe from a closure of a label: a transmission for one that crosses
 * the surface and a reflection otherwise, singular, diffuse or glossy as its closure is.
 **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - whether singular, then whether diffuse
MOYA_KERNEL inline Event scatteredBy(bsdf::Lobe lobe, bool singular, bool diffuse, std::uint32_t label) {
    Event out;
    out.type = lobe == bsdf::Lobe::Transmission ? EventType::Transmission : EventType::Reflection;
    if (singular) {
        out.scattering = Scattering::Singular;
    } else {
        out.scattering = diffuse ? Scattering::Diffuse : Scattering::Glossy;
    }
    out.label = label;
    return out;
}

/** The event a bounce makes along a direction a BSDF sampled. **/
MOYA_KERNEL inline Event scatteredBy(const bsdf::Sample & drawn) {
    return scatteredBy(drawn.lobe, drawn.specular, drawn.diffuse, drawn.label);
}

/** The event of a path that scatters at a point in a medium, of no scattering. **/
MOYA_KERNEL inline Event scatteredInMedium() {
    Event out;
    out.type = EventType::Volume;
    return out;
}

/**
 * The event of a light whose light a path gathers, with its group's label. A light an emitting
 * material made is an object.
 **/
MOYA_KERNEL inline Event litBy(const light::Light & light) {
    Event out;
    out.type = light.object ? EventType::Object : EventType::Light;
    out.label = light.label;
    return out;
}

/** The count of symbols an automaton reads under a count of labels. **/
MOYA_KERNEL inline std::uint32_t symbolsOf(std::uint32_t labels) {
    return kLabelled + (labels * kLabelSymbols);
}

/**
 * The symbol of an event. A reflection or a transmission of no scattering is read as a glossy one.
 * An event in a medium has one symbol, whatever its scattering, and so does an object. A label is
 * read on a light, a reflection and a transmission alone.
 **/
MOYA_KERNEL inline std::uint32_t symbolOf(const Event & event) {
    const std::uint32_t scattered = event.scattering == Scattering::None ? 1U : static_cast<std::uint32_t>(event.scattering) - 1U;
    const bool labelled = event.label != kNoLabel;
    const std::uint32_t first = labelled ? kLabelled + (event.label * kLabelSymbols) : 0U;
    switch (event.type) {
        case EventType::Camera:
            return kCameraSymbol;
        case EventType::Reflection:
            return first + kReflectionSymbol + scattered;
        case EventType::Transmission:
            return first + kTransmissionSymbol + scattered;
        case EventType::Volume:
            return kVolumeSymbol;
        case EventType::Object:
            return kObjectSymbol;
        case EventType::Light:
            break;
    }
    return labelled ? first : kLightSymbol;
}

};  // namespace v3d::moya::kernel::integrate
