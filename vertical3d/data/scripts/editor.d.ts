// The commands a script can run in the editor. The editor writes this file from its own
// commands, and a test checks the two agree.

declare namespace blend {
    function add(args?: { item?: string; source?: string; name?: string }): void;
    function hold(args?: { item?: string }): void;
    function release(args?: { item?: string }): void;
    function remove(args?: { item?: string; target?: string }): void;
    function rename(args?: { item?: string; target?: string; name?: string }): void;
    function use(args?: { item?: string; deformer?: string; target?: string }): void;
}

declare namespace brush {
    function add(): void;
    function on(): void;
    function remove(): void;
    function replace(): void;
    function set(args?: { brush?: string; radius?: number; strength?: number; falloff?: string; weight?: number; through?: boolean; mirror?: string; offset?: number; locked?: string[]; limit?: number; normalize?: boolean }): void;
    function smooth(): void;
}

declare namespace console {
    function log(...values: unknown[]): void;
}

declare namespace constraint {
    function aim(args?: { items?: string[]; target?: string; snap?: boolean; name?: string }): void;
    function enable(args?: { constraint?: string; on?: boolean }): void;
    function ik(args?: { items?: string[]; target?: string; snap?: boolean; name?: string }): void;
    function move(args?: { constraint?: string; place?: number }): void;
    function order(): void;
    function parent(args?: { items?: string[]; target?: string; snap?: boolean; name?: string }): void;
    function point(args?: { items?: string[]; target?: string; snap?: boolean; name?: string }): void;
    function remove(args?: { constraint?: string }): void;
    function rename(args?: { constraint?: string; name?: string }): void;
    function set(args?: { constraint?: string; setting?: string; value?: number; items?: string[]; target?: string; pole?: string }): void;
}

declare namespace create {
    function figure(args?: { name?: string }): void;
    function figure_from_psd(args?: { file?: string; name?: string; pixels?: number }): void;
    function group(args?: { items?: string[] }): void;
    function joint(args?: { parent?: string; translation?: [number, number, number] }): void;
    function joint_2d(args?: { parent?: string; translation?: [number, number, number] }): void;
    function lattice(args?: { counts?: number[]; interpolation?: string }): void;
}

declare namespace create.curve {
    function bezier(): void;
    function catmull_rom(): void;
    function nurbs(): void;
    function poly(): void;
}

declare namespace create.light {
    function distant(args?: { translation?: [number, number, number]; rotation?: [number, number, number] }): void;
    function point(args?: { translation?: [number, number, number]; rotation?: [number, number, number] }): void;
    function spot(args?: { translation?: [number, number, number]; rotation?: [number, number, number] }): void;
}

declare namespace create.ortho {
    function camera(args?: { translation?: [number, number, number]; rotation?: [number, number, number]; fov?: number; extent?: number; near?: number; far?: number }): void;
}

declare namespace create.perspective {
    function camera(args?: { translation?: [number, number, number]; rotation?: [number, number, number]; fov?: number; extent?: number; near?: number; far?: number }): void;
}

declare namespace create.poly {
    function cone(): void;
    function cube(): void;
    function cylinder(): void;
    function plane(): void;
}

declare namespace deform {
    function add(args?: { item?: string; kind?: string; name?: string }): void;
    function add_blend_shape(args?: { items?: string[] }): void;
    function add_skin(args?: { items?: string[] }): void;
    function add_wrap(args?: { items?: string[] }): void;
    function bind(args?: { item?: string; deformer?: string; joints?: string[]; resolution?: number; falloff?: number }): void;
    function enable(args?: { item?: string; deformer?: string; on?: boolean }): void;
    function map_group(args?: { item?: string; deformer?: string; group?: string; joint?: string }): void;
    function remove(args?: { item?: string; deformer?: string }): void;
    function rename(args?: { item?: string; deformer?: string; name?: string }): void;
    function reorder(args?: { item?: string; deformer?: string; place?: number }): void;
    function set(args?: { item?: string; deformer?: string; setting?: string; value?: number }): void;
    function skin_method(args?: { item?: string; deformer?: string; method?: string }): void;
    function unbind(args?: { item?: string; deformer?: string }): void;
}

declare namespace edit {
    function duplicate(args?: { items?: string[]; slots?: string[] }): void;
    function hide(args?: { items?: string[] }): void;
    function isolate(args?: { items?: string[] }): void;
    function make_unique(args?: { items?: string[] }): void;
    function redo(): void;
    function remove(args?: { items?: string[]; slots?: string[] }): void;
    function rename(args?: { item?: string; name?: string }): void;
    function rotation_order(args?: { items?: string[]; order?: string; keep_pose?: boolean }): void;
    function set(args?: { items?: string[]; path?: string; value?: number }): void;
    function show_all(): void;
    function undo(): void;
}

declare namespace figure {
    function add_images(args?: { files?: string[]; joint?: string }): void;
    function lit(args?: { figure?: string; lit?: boolean }): void;
    function pixels_per_unit(args?: { figure?: string; image?: string; pixels?: number }): void;
}

declare namespace image {
    function add_part(args?: { image?: string; name?: string; area?: number[] }): void;
    function match_layer(args?: { image?: string; part?: string; from?: string }): void;
    function path(args?: { image?: string; file?: string }): void;
    function pixels_per_unit(args?: { image?: string; pixels?: number }): void;
    function place_part(args?: { image?: string; part?: string; area?: number[] }): void;
    function read_again(args?: { image?: string }): void;
    function remove(args?: { image?: string }): void;
    function remove_part(args?: { image?: string; part?: string }): void;
    function rename(args?: { image?: string; name?: string }): void;
    function rename_part(args?: { image?: string; part?: string; name?: string }): void;
    function split_layer(args?: { image?: string; part?: string }): void;
}

declare namespace joint {
    function connect(args?: { item?: string; to?: string; to_tip?: boolean }): void;
    function draw(): void;
    function inherit(args?: { items?: string[]; inherit?: string; keep_place?: boolean }): void;
    function insert(args?: { item?: string; at?: number }): void;
    function length(args?: { items?: string[]; length?: number }): void;
    function mirror(args?: { items?: string[]; across?: string }): void;
    function move(args?: { items?: string[]; translation?: [number, number, number]; rotation?: [number, number, number]; beneath?: boolean }): void;
    function orient(args?: { items?: string[]; axis?: string; whole?: boolean }): void;
    function remove(args?: { items?: string[] }): void;
    function rest(args?: { items?: string[]; keep_motion?: boolean }): void;
    function rig_name(args?: { item?: string; name?: string }): void;
    function to_bind(args?: { items?: string[]; mesh?: string; whole?: boolean }): void;
    function to_rest(args?: { items?: string[]; whole?: boolean }): void;
}

declare namespace lattice {
    function fit(args?: { items?: string[]; counts?: number[]; interpolation?: string }): void;
    function interpolate(args?: { item?: string; interpolation?: string }): void;
    function resize(args?: { item?: string; counts?: number[] }): void;
    function use(args?: { item?: string; deformer?: string; lattice?: string }): void;
}

declare namespace material {
    function add_node(args?: { material?: string; definition?: string; name?: string }): void;
    function assign(args?: { items?: string[]; material?: string }): void;
    function assign_faces(args?: { parts?: string[]; material?: string }): void;
    function clear(args?: { material?: string; input?: string; node?: string; terminal?: string }): void;
    function create(args?: { name?: string }): void;
    function duplicate(args?: { material?: string }): void;
    function link(args?: { material?: string; from?: string; output?: string; input?: string; node?: string; terminal?: string }): void;
    function move_node(args?: { material?: string; node?: string; terminal?: string; position?: [number, number] }): void;
    function read_textures(args?: { file?: string; preset?: string; set?: string; material?: string; items?: string[] }): void;
    function remove(args?: { material?: string }): void;
    function remove_node(args?: { material?: string; node?: string; terminal?: string }): void;
    function remove_slot(args?: { item?: string; slot?: string }): void;
    function rename(args?: { material?: string; name?: string }): void;
    function rename_node(args?: { material?: string; node?: string; name?: string }): void;
    function rename_slot(args?: { item?: string; slot?: string; name?: string }): void;
    function set(args?: { material?: string; input?: string; value?: number; color?: [number, number] | [number, number, number] | [number, number, number, number]; vector?: [number, number] | [number, number, number] | [number, number, number, number]; text?: string; file?: string; on?: boolean; attribute?: string; space?: string; node?: string; terminal?: string }): void;
    function set_texture(args?: { material?: string; input?: string; file?: string; space?: string; uvs?: string; wrap_u?: string; wrap_v?: string; filter?: string; offset?: [number, number]; rotation?: number; uv_scale?: [number, number]; channel?: string; scale?: [number, number] | [number, number, number] | [number, number, number, number]; bias?: [number, number] | [number, number, number] | [number, number, number, number]; normal_scale?: number; green?: string; node?: string; terminal?: string }): void;
}

declare namespace mesh {
    function draw(): void;
    function erase(): void;
}

declare namespace project {
    function export_scene(args?: { file?: string }): void;
    function import_scene(args?: { file?: string; clip?: string }): void;
    function save(): void;
}

declare namespace region {
    function add(args?: { figure?: string; slot?: string; files?: string[]; name?: string; skin?: string }): void;
    function add_point_on_edge(args?: { figure?: string; slot?: string; region?: string; edge?: number[]; share?: number; skin?: string }): void;
    function add_points(args?: { figure?: string; slot?: string; region?: string; points?: [number, number][]; skin?: string }): void;
    function bind(args?: { figure?: string; slot?: string; region?: string; joints?: string[]; skin?: string }): void;
    function clip(args?: { figure?: string; slot?: string; region?: string; end?: string; outside?: boolean; skin?: string }): void;
    function color(args?: { figure?: string; slot?: string; region?: string; color?: [number, number] | [number, number, number] | [number, number, number, number]; skin?: string }): void;
    function draw(args?: { figure?: string; slot?: string; region?: string; points?: [number, number][]; handles?: [number, number][]; skin?: string }): void;
    function draw_edge(args?: { figure?: string; slot?: string; region?: string; from?: number; to?: [number, number]; edge?: number[]; share?: number; skin?: string }): void;
    function fix_edges(args?: { figure?: string; slot?: string; region?: string; edges?: number[]; skin?: string }): void;
    function images(args?: { figure?: string; slot?: string; region?: string; files?: string[]; shown?: number; resize?: boolean; skin?: string }): void;
    function link(args?: { figure?: string; slot?: string; region?: string; to?: string; to_skin?: string; name?: string; files?: string[]; skin?: string }): void;
    function mesh(args?: { figure?: string; slot?: string; region?: string; points?: [number, number][]; uvs?: [number, number][]; triangles?: number[]; skin?: string }): void;
    function move_points(args?: { figure?: string; slot?: string; region?: string; points?: number[]; to?: [number, number][]; image_stays?: boolean; skin?: string }): void;
    function path(args?: { figure?: string; slot?: string; region?: string; closed?: boolean; constant_speed?: boolean; skin?: string }): void;
    function place(args?: { figure?: string; slot?: string; region?: string; translation?: [number, number]; rotation?: number; scale?: [number, number]; size?: [number, number]; skin?: string }): void;
    function release_edges(args?: { figure?: string; slot?: string; region?: string; edges?: number[]; skin?: string }): void;
    function remove(args?: { figure?: string; slot?: string; region?: string; skin?: string }): void;
    function remove_points(args?: { figure?: string; slot?: string; region?: string; points?: number[]; skin?: string }): void;
    function rename(args?: { figure?: string; slot?: string; region?: string; name?: string; skin?: string }): void;
    function source(args?: { figure?: string; slot?: string; region?: string; source_slot?: string; source?: string; source_skin?: string; skin?: string }): void;
    function trace(args?: { figure?: string; slot?: string; region?: string; threshold?: number; tolerance?: number; padding?: number; speck?: number; spacing?: number; skin?: string }): void;
    function unbind(args?: { figure?: string; slot?: string; region?: string; skin?: string }): void;
    function unweld(args?: { figure?: string; slot?: string; region?: string; source_slot?: string; source?: string; source_skin?: string; skin?: string }): void;
    function weigh(args?: { figure?: string; slot?: string; region?: string; points?: number[]; joint?: string; weight?: number; normalize?: boolean; skin?: string }): void;
    function weld(args?: { figure?: string; slot?: string; region?: string; source_slot?: string; source?: string; source_skin?: string; distance?: number; skin?: string }): void;
}

declare namespace render {
    function batch(args?: { translation?: [number, number, number]; rotation?: [number, number, number]; fov?: number; extent?: number; near?: number; far?: number; orthographic?: boolean }): void;
    function batch_processes(args?: { count?: number }): void;
    function settings(): void;
    function stop(): void;
    function view(): void;
}

declare namespace select {
    function figure(args?: { items?: string[] }): void;
    function skeleton(args?: { items?: string[] }): void;
    function unweighted(args?: { item?: string; figure?: string; slot?: string; region?: string; skin?: string }): void;
    function weight_group(args?: { item?: string; figure?: string; slot?: string; region?: string; group?: string; skin?: string }): void;
}

declare namespace select.mask {
    function camera(): void;
    function curve(): void;
    function edge(): void;
    function face(): void;
    function handle(): void;
    function light(): void;
    function mesh(): void;
    function object(): void;
    function vertex(): void;
}

declare namespace skin {
    function add(args?: { figure?: string; name?: string }): void;
    function disown(args?: { figure?: string; skin?: string; joints?: string[] }): void;
    function duplicate(args?: { figure?: string; skin?: string; name?: string }): void;
    function own(args?: { figure?: string; skin?: string; joints?: string[] }): void;
    function put(args?: { figure?: string; slot?: string; region?: string; skin?: string; into?: string }): void;
    function remove(args?: { figure?: string; skin?: string }): void;
    function rename(args?: { figure?: string; skin?: string; name?: string }): void;
    function reorder(args?: { figure?: string; skin?: string; place?: number }): void;
    function take(args?: { figure?: string; slot?: string; region?: string; skin?: string }): void;
    function wear(args?: { figure?: string; skin?: string }): void;
}

declare namespace slot {
    function add(args?: { joint?: string; name?: string }): void;
    function add_box(args?: { figure?: string; slot?: string; points?: [number, number][]; name?: string; skin?: string }): void;
    function add_clip(args?: { figure?: string; slot?: string; points?: [number, number][]; end?: string; outside?: boolean; name?: string; skin?: string }): void;
    function add_path(args?: { figure?: string; slot?: string; points?: [number, number][]; handles?: [number, number][]; closed?: boolean; constant_speed?: boolean; name?: string; skin?: string }): void;
    function add_point(args?: { figure?: string; slot?: string; translation?: [number, number]; rotation?: number; name?: string; skin?: string }): void;
    function backward(args?: { slots?: string[] }): void;
    function blend(args?: { figure?: string; slot?: string; blend?: string }): void;
    function color(args?: { figure?: string; slot?: string; color?: [number, number] | [number, number, number] | [number, number, number, number] }): void;
    function dark_color(args?: { figure?: string; slot?: string; color?: [number, number, number] }): void;
    function duplicate(args?: { figure?: string; slot?: string; name?: string }): void;
    function forward(args?: { slots?: string[] }): void;
    function move(args?: { figure?: string; slot?: string; joint?: string; keep_place?: boolean }): void;
    function remove(args?: { figure?: string; slot?: string }): void;
    function rename(args?: { figure?: string; slot?: string; name?: string }): void;
    function reorder(args?: { figure?: string; slot?: string; place?: number }): void;
    function show(args?: { figure?: string; slot?: string; region?: string }): void;
    function to_back(args?: { slots?: string[] }): void;
    function to_front(args?: { slots?: string[] }): void;
}

declare namespace timeline {
    function auto_key(args?: { on?: boolean }): void;
    function delete_keys(args?: { keys?: string[] }): void;
    function interpolation(args?: { interpolation?: string; items?: string[]; path?: string; frame?: number }): void;
    function new_key_interpolation(args?: { interpolation?: string }): void;
    function range(args?: { start?: number; end?: number; rate?: number }): void;
    function set(args?: { items?: string[]; frame?: number }): void;
}

declare namespace timeline.playback {
    function first(): void;
    function first_key(args?: { items?: string[] }): void;
    function last(): void;
    function last_key(args?: { items?: string[] }): void;
    function next(): void;
    function next_key(args?: { items?: string[] }): void;
    function play(): void;
    function previous(): void;
    function previous_key(args?: { items?: string[] }): void;
    function stop(): void;
    function toggle(args?: { on?: boolean }): void;
}

declare namespace transform {
    function place(args?: { items?: string[]; translation?: [number, number, number]; rotation?: [number, number, number]; scale?: [number, number, number]; space?: string }): void;
    function rotate(): void;
    function scale(): void;
    function select(): void;
    function translate(): void;
}

declare namespace transform.poly {
    function clear_crease(args?: { parts?: string[] }): void;
    function clear_sharp(args?: { parts?: string[] }): void;
    function color(args?: { parts?: string[]; color?: [number, number, number] }): void;
    function crease(args?: { parts?: string[]; sharpness?: number }): void;
    function extrude_face(args?: { parts?: string[] }): void;
    function inset_face(args?: { parts?: string[] }): void;
    function mark_sharp(args?: { parts?: string[] }): void;
    function merge_vertices(args?: { parts?: string[] }): void;
    function move(args?: { parts?: string[]; offset?: [number, number, number] }): void;
    function project_uvs(args?: { parts?: string[]; min?: [number, number]; max?: [number, number] }): void;
    function shade_flat(args?: { parts?: string[] }): void;
    function shade_smooth(args?: { parts?: string[] }): void;
    function split_edge(args?: { parts?: string[] }): void;
    function split_face(args?: { parts?: string[] }): void;
}

declare namespace view {
    function weights(args?: { group?: string; limit?: number }): void;
}

declare namespace weight {
    function add(args?: { item?: string; figure?: string; slot?: string; region?: string; parts?: string[]; points?: number[]; group?: string; amount?: number; normalize?: boolean; locked?: string[]; skin?: string }): void;
    function add_group(args?: { item?: string; figure?: string; slot?: string; region?: string; name?: string; skin?: string }): void;
    function automatic(args?: { item?: string; figure?: string; slot?: string; region?: string; parts?: string[]; points?: number[]; deformer?: string; groups?: string[]; resolution?: number; falloff?: number; locked?: string[]; skin?: string }): void;
    function copy(args?: { item?: string; figure?: string; slot?: string; region?: string; parts?: string[]; points?: number[]; from?: string; from_slot?: string; from_region?: string; from_skin?: string; normalize?: boolean; locked?: string[]; skin?: string }): void;
    function limit(args?: { item?: string; figure?: string; slot?: string; region?: string; parts?: string[]; points?: number[]; count?: number; normalize?: boolean; locked?: string[]; skin?: string }): void;
    function mirror(args?: { item?: string; figure?: string; slot?: string; region?: string; parts?: string[]; points?: number[]; from?: string; to?: string; axis?: string; offset?: number; normalize?: boolean; locked?: string[]; skin?: string }): void;
    function normalize(args?: { item?: string; figure?: string; slot?: string; region?: string; parts?: string[]; points?: number[]; locked?: string[]; skin?: string }): void;
    function paint(args?: { item?: string; figure?: string; slot?: string; region?: string; group?: string; stroke?: [number, number, number][]; brush?: string; radius?: number; strength?: number; falloff?: string; weight?: number; eye?: [number, number, number]; toward?: [number, number, number]; through?: boolean; mirror?: string; offset?: number; locked?: string[]; limit?: number; normalize?: boolean; skin?: string }): void;
    function prune(args?: { item?: string; figure?: string; slot?: string; region?: string; parts?: string[]; points?: number[]; below?: number; normalize?: boolean; locked?: string[]; skin?: string }): void;
    function remove_group(args?: { item?: string; figure?: string; slot?: string; region?: string; group?: string; skin?: string }): void;
    function rename_group(args?: { item?: string; figure?: string; slot?: string; region?: string; group?: string; name?: string; skin?: string }): void;
    function reorder_group(args?: { item?: string; figure?: string; slot?: string; region?: string; group?: string; place?: number; skin?: string }): void;
    function scale(args?: { item?: string; figure?: string; slot?: string; region?: string; parts?: string[]; points?: number[]; group?: string; factor?: number; normalize?: boolean; locked?: string[]; skin?: string }): void;
    function set(args?: { item?: string; figure?: string; slot?: string; region?: string; parts?: string[]; points?: number[]; group?: string; weight?: number; normalize?: boolean; locked?: string[]; skin?: string }): void;
    function smooth(args?: { item?: string; figure?: string; slot?: string; region?: string; parts?: string[]; points?: number[]; group?: string; strength?: number; normalize?: boolean; locked?: string[]; skin?: string }): void;
}

declare namespace workspace {
    function open(args?: { name?: string }): void;
}

declare namespace wrap {
    function bind(args?: { item?: string; deformer?: string; surface?: string }): void;
}
