/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

// Tracing through Metal's own acceleration structures. metal.sh compiles this file once for each
// case, with TRIAL_CASE naming the kernel it takes, so a case that does not compile stops no other.

#include <metal_stdlib>
#include <metal_raytracing>

#include "Hit.h"
#include "Ray.h"

using metal::raytracing::acceleration_structure;
using metal::raytracing::instance_motion;
using metal::raytracing::instancing;
using metal::raytracing::intersection_function_table;
using metal::raytracing::intersection_query;
using metal::raytracing::intersection_type;
using metal::raytracing::intersector;
using metal::raytracing::max_levels;
using metal::raytracing::primitive_motion;
using metal::raytracing::triangle_data;

#define TRIAL_MESH 1
#define TRIAL_BOXES 2
#define TRIAL_BOXES_QUERY 3
#define TRIAL_CUT 4
#define TRIAL_CUT_QUERY 5
#define TRIAL_NESTED 6
#define TRIAL_NESTED_QUERY 7
#define TRIAL_INSTANCE_MOTION 8
#define TRIAL_VERTEX_MOTION 9
#define TRIAL_NESTED_MOTION 10

static metal::raytracing::ray rayOf(const device Ray & from) {
    return metal::raytracing::ray(float3(from.origin[0], from.origin[1], from.origin[2]),
        float3(from.direction[0], from.direction[1], from.direction[2]), from.start, from.end);
}

static Hit hitOf(float distance, uint primitive, uint outer, uint inner, float2 weights) {
    Hit out;
    out.distance = distance;
    out.primitive = primitive;
    out.outer = outer;
    out.inner = inner;
    out.weights[0] = weights.x;
    out.weights[1] = weights.y;
    return out;
}

static Hit miss() {
    return hitOf(-1.0f, 0, 0, 0, float2(0.0f));
}

/** A ray's nearer distance to a sphere, or a negative one where it passes by. **/
static float sphereAt(float3 origin, float3 direction, float4 sphere) {
    const float a = metal::dot(direction, direction);
    const float3 from = origin - sphere.xyz;
    const float b = metal::dot(from, direction);
    const float3 nearest = from - (direction * (b / a));
    const float left = (sphere.w * sphere.w) - metal::dot(nearest, nearest);
    return left < 0.0f ? -1.0f : (-b / a) - metal::sqrt(left / a);
}

#if TRIAL_CASE == TRIAL_MESH

kernel void trace(const device Ray * rays [[buffer(0)]], device Hit * hits [[buffer(1)]], acceleration_structure<> scene [[buffer(2)]],
    uint at [[thread_position_in_grid]]) {
    intersector<triangle_data> tracer;
    const intersector<triangle_data>::result_type met = tracer.intersect(rayOf(rays[at]), scene);
    hits[at] = met.type == intersection_type::none ? miss() : hitOf(met.distance, met.primitive_id, 0, 0, met.triangle_barycentric_coord);
}

#elif TRIAL_CASE == TRIAL_BOXES

struct BoxHit {
    bool accept [[accept_intersection]];
    float distance [[distance]];
};

[[intersection(bounding_box)]] BoxHit candidate(float3 origin [[origin]], float3 direction [[direction]], float least [[min_distance]],
    float most [[max_distance]], uint primitive [[primitive_id]], const device metal::packed_float4 * spheres [[buffer(0)]]) {
    const float distance = sphereAt(origin, direction, float4(spheres[primitive]));
    BoxHit out;
    out.accept = distance >= least && distance <= most;
    out.distance = distance;
    return out;
}

kernel void trace(const device Ray * rays [[buffer(0)]], device Hit * hits [[buffer(1)]], acceleration_structure<> scene [[buffer(2)]],
    intersection_function_table<> table [[buffer(3)]], uint at [[thread_position_in_grid]]) {
    intersector<> tracer;
    const intersector<>::result_type met = tracer.intersect(rayOf(rays[at]), scene, table);
    hits[at] = met.type == intersection_type::none ? miss() : hitOf(met.distance, met.primitive_id, 0, 0, float2(0.0f));
}

#elif TRIAL_CASE == TRIAL_BOXES_QUERY

kernel void trace(const device Ray * rays [[buffer(0)]], device Hit * hits [[buffer(1)]], acceleration_structure<> scene [[buffer(2)]],
    const device metal::packed_float4 * spheres [[buffer(4)]], uint at [[thread_position_in_grid]]) {
    const metal::raytracing::ray ray = rayOf(rays[at]);
    intersection_query<> query;
    query.reset(ray, scene);
    float nearest = ray.max_distance;
    while (query.next()) {
        const float distance = sphereAt(ray.origin, ray.direction, float4(spheres[query.get_candidate_primitive_id()]));
        if (distance >= ray.min_distance && distance < nearest) {
            nearest = distance;
            query.commit_bounding_box_intersection(distance);
        }
    }
    hits[at] = query.get_committed_intersection_type() == intersection_type::none
        ? miss() : hitOf(query.get_committed_distance(), query.get_committed_primitive_id(), 0, 0, float2(0.0f));
}

#elif TRIAL_CASE == TRIAL_CUT

[[intersection(triangle, triangle_data)]] bool candidate(float2 weights [[barycentric_coord]]) {
    return weights.x + weights.y <= 0.5f;
}

kernel void trace(const device Ray * rays [[buffer(0)]], device Hit * hits [[buffer(1)]], acceleration_structure<> scene [[buffer(2)]],
    intersection_function_table<triangle_data> table [[buffer(3)]], uint at [[thread_position_in_grid]]) {
    intersector<triangle_data> tracer;
    const intersector<triangle_data>::result_type met = tracer.intersect(rayOf(rays[at]), scene, table);
    hits[at] = met.type == intersection_type::none ? miss() : hitOf(met.distance, met.primitive_id, 0, 0, met.triangle_barycentric_coord);
}

#elif TRIAL_CASE == TRIAL_CUT_QUERY

kernel void trace(const device Ray * rays [[buffer(0)]], device Hit * hits [[buffer(1)]], acceleration_structure<> scene [[buffer(2)]],
    uint at [[thread_position_in_grid]]) {
    intersection_query<triangle_data> query;
    query.reset(rayOf(rays[at]), scene);
    while (query.next()) {
        const float2 weights = query.get_candidate_triangle_barycentric_coord();
        if (weights.x + weights.y <= 0.5f) {
            query.commit_triangle_intersection();
        }
    }
    hits[at] = query.get_committed_intersection_type() == intersection_type::none
        ? miss() : hitOf(query.get_committed_distance(), query.get_committed_primitive_id(), 0, 0, query.get_committed_triangle_barycentric_coord());
}

#elif TRIAL_CASE == TRIAL_NESTED

kernel void trace(const device Ray * rays [[buffer(0)]], device Hit * hits [[buffer(1)]], acceleration_structure<instancing> scene [[buffer(2)]],
    uint at [[thread_position_in_grid]]) {
    intersector<instancing, max_levels<3>, triangle_data> tracer;
    const auto met = tracer.intersect(rayOf(rays[at]), scene);
    hits[at] = met.type == intersection_type::none
        ? miss() : hitOf(met.distance, met.primitive_id, met.instance_id[0], met.instance_id[1], met.triangle_barycentric_coord);
}

#elif TRIAL_CASE == TRIAL_NESTED_QUERY

kernel void trace(const device Ray * rays [[buffer(0)]], device Hit * hits [[buffer(1)]], acceleration_structure<instancing> scene [[buffer(2)]],
    uint at [[thread_position_in_grid]]) {
    intersection_query<instancing, max_levels<3>, triangle_data> query;
    query.reset(rayOf(rays[at]), scene);
    query.next();
    hits[at] = query.get_committed_intersection_type() == intersection_type::none
        ? miss() : hitOf(query.get_committed_distance(), query.get_committed_primitive_id(), query.get_committed_instance_id(0),
            query.get_committed_instance_id(1), query.get_committed_triangle_barycentric_coord());
}

#elif TRIAL_CASE == TRIAL_INSTANCE_MOTION

kernel void trace(const device Ray * rays [[buffer(0)]], device Hit * hits [[buffer(1)]],
    acceleration_structure<instancing, instance_motion> scene [[buffer(2)]], uint at [[thread_position_in_grid]]) {
    intersector<instancing, triangle_data, instance_motion> tracer;
    const auto met = tracer.intersect(rayOf(rays[at]), scene, ~0U, rays[at].time);
    hits[at] = met.type == intersection_type::none
        ? miss() : hitOf(met.distance, met.primitive_id, 0, met.instance_id, met.triangle_barycentric_coord);
}

#elif TRIAL_CASE == TRIAL_VERTEX_MOTION

kernel void trace(const device Ray * rays [[buffer(0)]], device Hit * hits [[buffer(1)]], acceleration_structure<primitive_motion> scene [[buffer(2)]],
    uint at [[thread_position_in_grid]]) {
    intersector<triangle_data, primitive_motion> tracer;
    const auto met = tracer.intersect(rayOf(rays[at]), scene, rays[at].time);
    hits[at] = met.type == intersection_type::none ? miss() : hitOf(met.distance, met.primitive_id, 0, 0, met.triangle_barycentric_coord);
}

#elif TRIAL_CASE == TRIAL_NESTED_MOTION

kernel void trace(const device Ray * rays [[buffer(0)]], device Hit * hits [[buffer(1)]],
    acceleration_structure<instancing, instance_motion> scene [[buffer(2)]], uint at [[thread_position_in_grid]]) {
    intersector<instancing, max_levels<3>, triangle_data, instance_motion> tracer;
    const auto met = tracer.intersect(rayOf(rays[at]), scene, ~0U, rays[at].time);
    hits[at] = met.type == intersection_type::none
        ? miss() : hitOf(met.distance, met.primitive_id, met.instance_id[0], met.instance_id[1], met.triangle_barycentric_coord);
}

#endif
