// Builds a scene of two pillars, turns one of them from the first frame to the third, saves the
// project and renders it.
//
// A relative file is read from the project's directory, so pillars.glb, beside this script, is
// copied there first. The file places one mesh on two nodes, and the import makes two items that
// share it, which the project saves once. Each key is made where the item stands when it is set,
// and then made linear, so the pillar turns at an even rate. A camera and a light need every
// value given when there is no view to take one from. The batch renders every frame of the
// timeline from each camera, into the project's renders directory, and a headless run waits for
// it before it ends.

project.import_scene({ file: 'pillars.glb' });
transform.place({ items: ['LeftPillar'], translation: [-2, 0, 0] });
transform.place({ items: ['RightPillar'], translation: [2, 0, 0], scale: [1, 1.5, 1] });

// the pillar turns about its length before it leans
edit.rotation_order({ items: ['RightPillar'], order: 'YXZ' });
timeline.set({ items: ['RightPillar'], frame: 1 });
transform.place({ items: ['RightPillar'], rotation: [0, 90, 15] });
timeline.set({ items: ['RightPillar'], frame: 3 });
for (const frame of [1, 3]) {
    timeline.interpolation({ interpolation: 'linear', items: ['RightPillar'], frame });
}

// a camera or a light with no rotation faces +z, so the camera stands at -z to face the pillars
create.perspective.camera({ translation: [0, 1.5, -8], rotation: [5, 0, 0], fov: 45, extent: 5, near: 0.1, far: 100 });
create.light.distant({ translation: [0, 5, 5], rotation: [45, 20, 0] });
project.save();
render.batch();
