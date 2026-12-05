/*
 * Vertical3D
 * Copyright(c) 2023 Joshua Farr(josh@farrcraft.com)
 */

#include "Scene.h"

#include <api/type/Random.h>
#include <demos/voxel/src/engine/MortonCode.h>
#include <demos/voxel/src/game/Player.h>
#include <demos/voxel/src/voxel/Chunk.h>
#include <demos/voxel/src/voxel/TerrainMap.h>
#include <demos/voxel/src/voxel/Voxel.h>

#include <cstddef>
#include <cstdint>

#define GLM_ENABLE_EXPERIMENTAL 1

#include <glm/gtx/string_cast.hpp>

Scene::Scene(uint64_t seed) {
    v3d::type::Random random(seed);
    player_.reset(new Player(SPAWN_POSITION));

    // generate the terrain heightmap
    TerrainMap terrain;
    terrain.generate();

    // block dimensions of the world / chunk size
    const size_t chunkSize = 16;
    const unsigned int worldHeight = 64 / chunkSize;
    const unsigned int worldWidth = 256 / chunkSize;
    const unsigned int worldDepth = 256 / chunkSize;

    unsigned int hash = 0;

    // populate world chunks
    boost::shared_ptr<Chunk> chunk;
    for (unsigned int x = 0; x < worldWidth; x++) {
        for (unsigned int y = 0; y < worldHeight; y++) {
            for (unsigned int z = 0; z < worldDepth; z++) {
                const glm::ivec3 pos(x, y, z);
                // Chunk scales the heightmap against a ceiling measured in blocks, so it
                // takes the world's block height, not its chunk count.
                // the solid block types are numbered 1 to 16
                const Voxel::BlockType type = static_cast<Voxel::BlockType>(random.below(16) + 1);
                chunk.reset(new Chunk(&terrain, pos, static_cast<unsigned int>(worldHeight * chunkSize), type));
                hash = MortonCode::encode(pos);
                chunks_[hash] = chunk;
            }
        }
    }
}

boost::unordered_map<unsigned int, boost::shared_ptr<Chunk> > & Scene::chunks() {
    return chunks_;
}


boost::shared_ptr<Player> Scene::player() {
    return player_;
}

void Scene::tick(float step) {
    player_->tick(step);
}

