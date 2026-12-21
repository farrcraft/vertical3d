/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/rig/Clip.h>
#include <api/animation/rig/Rig.h>
#include <api/asset/Asset.h>
#include <api/image/Image.h>

#include <map>
#include <string>
#include <vector>

#include <boost/shared_ptr.hpp>

namespace v3d::asset::media::kind {
/**
 * The cut-out rigs of a file, with their clips, as the asset manager hands them out.
 **/
class Rig : public Asset {
 public:
    /**
     * One rig and the clips that play it.
     **/
    struct Figure final {
        boost::shared_ptr<const v3d::animation::rig::Rig> rig;
        std::vector<v3d::animation::rig::Clip> clips;
    };

    /**
     **/
    Rig(const std::string& name, const std::vector<Figure>& figures, const std::map<std::string, boost::shared_ptr<v3d::image::Image>>& textures,
        const std::vector<std::string>& notes = {});

    /**
     * The file's rigs, in the order its V3D_rig lists them. There is at least one.
     **/
    const std::vector<Figure>& figures() const;

    /**
     * The pixels of a texture a rig's images name, when the file stored them instead of a uri.
     *
     * A rig names a texture stored in another file by its uri, which the app resolves as it
     * resolves any other picture. It names a texture stored in this one by the image's name, or
     * "image N" for the file's image N when it has none, and the decoded pixels arrive here.
     *
     * @param texture the name a rig's image gives its texture
     * @return the pixels, or null for a texture in another file or one that does not decode
     **/
    boost::shared_ptr<v3d::image::Image> texture(const std::string& texture) const;

    /**
     * What the file held that the rigs leave out, one line each, such as the keys of a node no
     * rig holds or a texture that does not decode, with the reason.
     **/
    const std::vector<std::string>& notes() const;

 private:
    std::vector<Figure> figures_;
    std::map<std::string, boost::shared_ptr<v3d::image::Image>> textures_;
    std::vector<std::string> notes_;
};
};  // namespace v3d::asset::media::kind
