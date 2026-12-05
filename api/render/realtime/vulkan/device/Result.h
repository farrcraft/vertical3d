
/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vulkan/vulkan.h>

#include <stdexcept>
#include <string>

namespace v3d::render::realtime::vulkan::device {

/**
 * @param result a result code returned by any of the vulkan entry points
 * @return a readable form of the code, or its numeric value when it has no name here
 **/
std::string resultString(VkResult result);

/**
 * What the renderer throws when the driver, the device or the platform refuses a call that was
 * made correctly. Memory running out, a lost device, a lost surface and a machine with no device
 * that can draw are refusals. The renderer's public calls catch it and return its message as a
 * type::Failure. A broken precondition throws std::logic_error or a plain std::runtime_error
 * instead, and passes through them.
 **/
class Refused final : public std::runtime_error {
 public:
    using std::runtime_error::runtime_error;
};

/**
 * What a failed call throws: what was being attempted, then the result in words.
 * @param result the code the failed call returned
 * @param what the attempt, as "Unable to ..."
 **/
Refused failure(VkResult result, const std::string& what);

/**
 * Throw failure() unless the call succeeded.
 * @param result the code the call returned
 * @param what the attempt, as "Unable to ...", named in what is thrown
 * @param tolerated a second result that is not a failure, such as VK_INCOMPLETE for a call
 *        that filled what it was given and had more
 **/
void check(VkResult result, const std::string& what, VkResult tolerated = VK_SUCCESS);

};  // namespace v3d::render::realtime::vulkan::device
