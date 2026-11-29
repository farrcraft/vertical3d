/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "DrawItem.h"

#include <glm/mat4x4.hpp>
#include <glm/vec4.hpp>

#include <boost/shared_ptr.hpp>

namespace v3d::render::realtime::frame {

class RenderTarget;

/**
 * One pass of a frame: a target, whether to clear it, a camera, and the draw items to record
 * into it.
 *
 * 2D and 3D drawing differ by pass, not by engine. A sprite pass has no depth buffer and
 * painter ordering, a scene pass has depth and front to back ordering, and an editor
 * viewport is one more pass over the same device.
 *
 * A pass draws into the swapchain image unless target() names an offscreen target.
 **/
class Pass final {
 public:
    /**
     * The arguments to vkCmdSetDepthBias. constant is an offset in units of the depth format's
     * smallest step, slope is scaled by the polygon's depth slope, and clamp is the largest
     * bias allowed, or zero for no limit.
     **/
    struct DepthBias final {
        float constant;
        float slope;
        float clamp;
    };

    /**
     * @param name what the pass is for, used in error messages and in Timings
     **/
    explicit Pass(const std::string& name);

    /**
     * @return the name the pass was created with
     **/
    const std::string& name() const noexcept;

    /**
     * Clear the target to a colour before anything in the pass draws. A pass that does not
     * clear draws over whatever the pass before it left, which means the first pass of a frame
     * should always clear.
     **/
    void clearColour(const glm::vec4& colour) noexcept;

    /**
     * Leave whatever is in the target and draw over it.
     **/
    void keepColour() noexcept;

    /**
     * @return whether the pass clears its target before drawing
     **/
    bool clears() const noexcept;

    /**
     * @return the colour the target is cleared to
     **/
    const glm::vec4& clearColour() const noexcept;

    /**
     * Whether the pass depth tests. 2D passes do not, because they rely on painter ordering.
     *
     * A pass that asks for depth is given a depth image the size of what it draws into. A
     * pass on the swapchain gets DeviceContext's depth buffer, allocated the first frame a
     * pass asks for it. A pass with a target gets the target's own. Depth is cleared exactly
     * when colour is, so a pass drawing on top of what the pass before it left keeps that
     * pass's depth too.
     **/
    void depth(bool enabled) noexcept;

    /**
     * @return whether the pass depth tests
     **/
    bool depth() const noexcept;

    /**
     * Draw into an offscreen target rather than into the swapchain image.
     *
     * Recorder leaves a target readable by every pass after the last one that drew
     * into it. A pass sampling what an earlier pass rendered names that target's texture as
     * a material like any other, and declares it with reads().
     *
     * A pipeline is built against the format of what it draws into, so a pass whose target
     * is not the swapchain's format needs a pipeline built for that format. Recorder
     * throws when a pipeline is bound in a pass whose target has a different format.
     *
     * Passing an empty pointer puts the pass back on the swapchain image.
     **/
    void target(const boost::shared_ptr<RenderTarget>& target) noexcept;

    /**
     * Which layer of a layered target's depth the pass draws into, as one cascade of a shadow
     * map does. Zero, the default, is the only layer of any other target. Recorder throws for
     * a layer the target does not have.
     *
     * Kept across reset(), as the target is.
     **/
    void layer(uint32_t layer) noexcept;

    /**
     * @return the layer the pass draws into
     **/
    uint32_t layer() const noexcept;

    /**
     * @return the target the pass draws into, or an empty pointer for the swapchain image
     **/
    const boost::shared_ptr<RenderTarget>& target() const noexcept;

    /**
     * Declare that this pass samples what another pass drew into a target, so the frame
     * records every pass drawing into it first. Naming the target this pass draws into
     * orders nothing, so a pass reading its own previous() frame can name it safely.
     *
     * Kept across reset(), as the target is, because it is configuration rather than
     * per-frame content.
     **/
    void reads(const boost::shared_ptr<RenderTarget>& target);

    /**
     * @return the targets this pass samples, in the order they were named
     **/
    const std::vector<boost::shared_ptr<RenderTarget>>& reads() const noexcept;

    /**
     * The region of the target the pass draws into, as x, y, width, height in pixels.
     * A width or height of zero means the whole target, which is the default. A smaller
     * region lets several viewports share one target.
     **/
    void viewport(const glm::vec4& region) noexcept;

    /**
     * @return the region of the target the pass draws into
     **/
    const glm::vec4& viewport() const noexcept;

    /**
     * The camera every item in the pass draws through, bound once at set 0 rather than
     * pushed per draw.
     *
     * Both default to the identity, which suits a 2D pass: a canvas carries its own
     * orthographic projection in a push constant and nothing reads set 0.
     **/
    void camera(const glm::mat4& view, const glm::mat4& projection) noexcept;

    /**
     * @return the world to view transform the pass draws through
     **/
    const glm::mat4& view() const noexcept;

    /**
     * @return the view to clip transform the pass draws through
     **/
    const glm::mat4& projection() const noexcept;

    /**
     * What the pass binds at set 2 for every item whose pipeline declares one - the light,
     * the shadow map and whatever else a lit scene shares across a pass.
     *
     * Bound once for the pass, like the camera, and only for pipelines that declare a set
     * 2, so a quad drawn in the same pass binds nothing extra. An item whose pipeline
     * declares one, in a pass that names none, is an error at record time.
     *
     * The set is written for one frame in flight, so it is named again each frame. reset()
     * drops it.
     *
     * @param set a set allocated against the layout those pipelines declare at 2, or null
     *        for none
     **/
    void scene(VkDescriptorSet set) noexcept;

    /**
     * @return what the pass binds at set 2, or null
     **/
    VkDescriptorSet scene() const noexcept;

    /**
     * The depth bias every pipeline built with one draws at in this pass.
     *
     * The bias belongs to the pass, not the item. It depends on the target's depth format and
     * the light's angle, and every caster in a shadow pass shares both. A
     * pipeline built without one ignores it, so other geometry can share the pass. An item
     * whose pipeline was built with one, in a pass that names none, is an error at record
     * time. Otherwise Vulkan would draw with whatever bias was last set, and report nothing.
     **/
    void depthBias(float constant, float slope, float clamp = 0.0F) noexcept;

    /**
     * @return the bias the pass draws at, or nothing when it names none
     **/
    const std::optional<DepthBias>& depthBias() const noexcept;

    /**
     * Whether the pipelines that allow it write depth in this pass.
     *
     * A pipeline built with depth writing dynamic, which the line and world quad pipelines are,
     * writes depth in this pass if this is true and does not if it is false. Any other pipeline
     * ignores it: a lit surface is opaque and always writes. Empty by default, which draws every
     * pipeline as it was built.
     *
     * Translucent lines that share edges need it off, or the first line on an edge hides the
     * second and draw order decides the colour.
     *
     * @param write the choice, or nothing to draw each pipeline as built
     **/
    void depthWrite(std::optional<bool> write) noexcept;

    /**
     * @return the pass's choice, or nothing when it makes none
     **/
    std::optional<bool> depthWrite() const noexcept;

    /**
     * Record the pass's items in sort key order rather than in submission order.
     *
     * Off by default, because 2D content is painter ordered. The key sorts by pipeline and
     * material within a layer, so sorting a canvas's batches would put a panel over the text
     * on it. Sorting is meant for a depth tested scene pass, which has one item per object.
     * Grouping those by pipeline and material lets Recorder skip rebinding between them.
     *
     * The sort is stable, so items whose keys are equal keep the order they arrived in.
     **/
    void sort(bool enabled) noexcept;  // NOLINT(build/include_what_you_use) - the name, not std::sort

    /**
     * @return whether the pass is recorded in sort key order
     **/
    bool sorts() const noexcept;

    /**
     * Add a draw item to the pass. The engine decides when it is recorded.
     *
     * The key's pipeline and material are taken from the item's handles here, so whatever a
     * caller set them to is replaced. Its layer and depth are the caller's.
     **/
    void submit(const DrawItem& item);

    /**
     * @return the items submitted to the pass, in submission order
     **/
    const std::vector<DrawItem>& items() const noexcept;

    /**
     * The items in the order the engine records them - submission order, or sort key
     * order when the pass sorts.
     *
     * They come back as pointers because a draw item carries its push constant block by
     * value, so sorting the queue itself would move a hundred-odd bytes per swap. The
     * pointers are into the pass's own queue and stay valid until the next submit() or
     * reset().
     *
     * @param into cleared and filled with the items
     **/
    void ordered(std::vector<const DrawItem*>* into) const;

    /**
     * Drop what belongs to one frame: the submitted items and the scene set. The rest is the
     * pass's configuration, which is kept. Called at the end of a frame, so the next one
     * starts from an empty queue without reallocating.
     **/
    void reset() noexcept;

 private:
    /**
     * A handle's slot as a key field. Slots that do not fit in sixteen bits, and an unset handle,
     * share the last value. Items with those slots may cost extra binds, but the order of layers
     * is unaffected.
     **/
    static uint16_t slot(uint32_t id) noexcept;

    std::string name_;
    glm::vec4 clearColour_;
    glm::vec4 viewport_;
    glm::mat4 view_;
    glm::mat4 projection_;
    std::vector<DrawItem> items_;
    boost::shared_ptr<RenderTarget> target_;
    std::vector<boost::shared_ptr<RenderTarget>> reads_;
    uint32_t layer_ = 0;
    VkDescriptorSet scene_;
    std::optional<DepthBias> bias_;
    std::optional<bool> write_;
    bool clears_;
    bool depth_;
    bool sorts_;
};

};  // namespace v3d::render::realtime::frame
