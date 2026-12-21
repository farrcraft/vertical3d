// Models a hovering service robot, keys it over two seconds, saves the project and exports the
// scene as glTF and as USD.
//
// Each part starts as a primitive, one unit across and centred on its origin, and is shaped by
// moving its faces in its own space. A new item is the selection, so edit.rename names it before
// anything else is made. A cube's faces are numbered -z, +x, +y, -x, +z and -y. Its first twelve
// half edges belong to the -z, +x and +y faces, four each: f[2] is the top, and e[0] and e[2] are
// opposite edges of the -z face. Each part is modelled facing -z, and the whole robot is turned
// half a turn at the end, so it faces +z, the way a glTF asset faces and the Front view looks.
// An extrude or an inset keeps each face's number and adds its new faces after the others, so a
// face can be extruded or inset again by the same number. An extruded face has not moved until
// transform.poly.move moves it.

/** Make a cube and name it, so every later line can name it too. */
function cube(name: string): void {
    create.poly.cube();
    edit.rename({ name });
}

/** Pull a face out of its item along an offset, on a ring of new faces. */
function pull(face: string, offset: [number, number, number]): void {
    transform.poly.extrude_face({ parts: [face] });
    transform.poly.move({ parts: [face], offset });
}

// The body is 0.8 wide, a metre tall and 0.6 deep. Its outline is creased and its edges hard, so
// the faces shade smooth within it. The faces an extrude or an inset adds after take both from
// the faces they grow from.
cube('Body');
transform.poly.move({ parts: ['Body.f[1]'], offset: [-0.1, 0, 0] });
transform.poly.move({ parts: ['Body.f[3]'], offset: [0.1, 0, 0] });
transform.poly.move({ parts: ['Body.f[0]'], offset: [0, 0, 0.2] });
transform.poly.move({ parts: ['Body.f[4]'], offset: [0, 0, -0.2] });
transform.poly.shade_smooth({ parts: ['Body.f[0:5]'] });
transform.poly.mark_sharp({ parts: ['Body.e[0:23]'] });
transform.poly.crease({ parts: ['Body.e[0:23]'], sharpness: 2 });
// a neck on top, a thruster underneath with a hollow in it, and a panel set into the chest
transform.poly.inset_face({ parts: ['Body.f[2]'] });
pull('Body.f[2]', [0, 0.1, 0]);
transform.poly.inset_face({ parts: ['Body.f[5]'] });
pull('Body.f[5]', [0, -0.15, 0]);
transform.poly.inset_face({ parts: ['Body.f[5]'] });
pull('Body.f[5]', [0, 0.1, 0]);
transform.poly.inset_face({ parts: ['Body.f[0]'] });
pull('Body.f[0]', [0, 0, 0.04]);

// The head is 0.5 wide, 0.35 tall and 0.4 deep, and sits on the neck. Splitting the front's two
// side edges adds vertices 8 and 9 at their middles, and a split between them cuts the front in
// two. The visor is set into the half the front face keeps.
cube('Head');
transform.poly.move({ parts: ['Head.f[1]'], offset: [-0.25, 0, 0] });
transform.poly.move({ parts: ['Head.f[3]'], offset: [0.25, 0, 0] });
transform.poly.move({ parts: ['Head.f[2]'], offset: [0, -0.325, 0] });
transform.poly.move({ parts: ['Head.f[5]'], offset: [0, 0.325, 0] });
transform.poly.move({ parts: ['Head.f[0]'], offset: [0, 0, 0.3] });
transform.poly.move({ parts: ['Head.f[4]'], offset: [0, 0, -0.3] });
transform.poly.split_edge({ parts: ['Head.e[0]', 'Head.e[2]'] });
transform.poly.split_face({ parts: ['Head.v[8:9]'] });
transform.poly.inset_face({ parts: ['Head.f[0]'] });
pull('Head.f[0]', [0, 0, 0.03]);
transform.place({ items: ['Head'], translation: [0, 0.775, 0] });

// an antenna on the head, with a lit tip
create.poly.cylinder();
edit.rename({ name: 'Antenna' });
transform.place({ items: ['Antenna'], translation: [0, 1.05, 0], scale: [0.03, 0.2, 0.03] });
cube('Tip');
transform.poly.color({ parts: ['Tip.f[0:5]'], color: [1, 0.2, 0.05] });
transform.place({ items: ['Tip'], translation: [0, 1.18, 0], scale: [0.06, 0.06, 0.06] });

/** An arm 0.2 thick and 0.6 long, with a narrower hand pulled from its end. */
function arm(name: string, x: number, tilt: number): void {
    cube(name);
    transform.poly.move({ parts: [`${name}.f[1]`], offset: [-0.4, 0, 0] });
    transform.poly.move({ parts: [`${name}.f[3]`], offset: [0.4, 0, 0] });
    transform.poly.move({ parts: [`${name}.f[0]`], offset: [0, 0, 0.4] });
    transform.poly.move({ parts: [`${name}.f[4]`], offset: [0, 0, -0.4] });
    transform.poly.move({ parts: [`${name}.f[2]`], offset: [0, -0.2, 0] });
    transform.poly.move({ parts: [`${name}.f[5]`], offset: [0, 0.2, 0] });
    transform.poly.inset_face({ parts: [`${name}.f[5]`] });
    pull(`${name}.f[5]`, [0, -0.12, 0]);
    transform.poly.shade_smooth({ parts: [`${name}.f[0:13]`] });
    transform.place({ items: [name], translation: [x, 0.05, 0], rotation: [0, 0, tilt] });
}
arm('ArmLeft', -0.52, -10);
arm('ArmRight', 0.52, 10);

// The head turns with its antenna, and the whole robot rises and falls. A group goes at the mean
// of its items' origins, which is on the robot's centre line for both.
create.group({ items: ['Head', 'Antenna', 'Tip'] });
edit.rename({ name: 'HeadTurn' });
create.group({ items: ['Body', 'HeadTurn', 'ArmLeft', 'ArmRight'] });
edit.rename({ name: 'Robot' });

// Two seconds at 24 frames a second. A key is made where the item stands when it is set, so the
// first and last keys are set before the item moves for the keys between them. The robot is
// turned to face +z, which puts the arm modelled at -x on its right side, at +x.
timeline.range({ start: 1, end: 49 });
transform.place({ items: ['Robot'], translation: [0, 1, 0], rotation: [0, 180, 0] });
for (const frame of [1, 49]) {
    timeline.set({ items: ['Robot', 'HeadTurn'], frame });
}
transform.place({ items: ['Robot'], translation: [0, 1.2, 0] });
timeline.set({ items: ['Robot'], frame: 25 });
transform.place({ items: ['HeadTurn'], rotation: [0, 35, 0] });
timeline.set({ items: ['HeadTurn'], frame: 13 });
transform.place({ items: ['HeadTurn'], rotation: [0, -35, 0] });
timeline.set({ items: ['HeadTurn'], frame: 37 });

// a camera or a light with no rotation faces +z, so the camera stands at +z and is turned half a
// turn to face the robot. It closes in on the robot by narrowing its field of view
create.perspective.camera({ translation: [0, 1.5, 4], rotation: [5, 180, 0], fov: 40, extent: 5, near: 0.1, far: 100 });
edit.rename({ name: 'Shot' });
timeline.set({ items: ['Shot'], frame: 1 });
edit.set({ items: ['Shot'], path: 'lens.fov', value: 28 });
timeline.set({ items: ['Shot'], frame: 49 });
create.light.distant({ translation: [-2, 4, 3], rotation: [45, 150, 0] });
edit.rename({ name: 'Sun' });

project.save();
project.export_scene({ file: 'robot.glb' });
project.export_scene({ file: 'robot.usda' });
