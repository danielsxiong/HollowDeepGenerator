const assert = require("node:assert/strict");
require("../Web/module.js");
const {generate, center, inside, move, route, canStand, chase} = require("../Web/layout.js");

const ref = generate(13, 1);
assert.deepEqual([ref.rooms, ref.loops, ref.regions.length, ref.walls.filter(w => w.shared).length], [15,3,90,6]);
assert.ok(Math.abs(ref.coverage - 0.454647) < 0.00001);
assert.ok(Math.abs(ref.width - 105.00327) < 0.001 && Math.abs(ref.height - 144.53175) < 0.001);
assert.ok(Math.abs(ref.entrance.x - 15.39569) < 0.001 && Math.abs(ref.entrance.y - 8.66203) < 0.001);
assert.ok(Math.abs(center(ref.stairs).x - 24.31625) < 0.001 && Math.abs(center(ref.stairs).y + 35.82975) < 0.001);
assert.throws(() => generate(0, 8), RangeError);
assert.throws(() => generate(2147483648, 1), RangeError);

const seeds = [-2147483648,-1,2147483647, ...Array.from({length:100}, (_,i) => i)];
for (const seed of seeds) {
  let last = 0;
  for (let floor = 1; floor <= 7; ++floor) {
    const p = generate(seed, floor);
    const tag = "Seed " + seed + ", floor " + floor;
    assert.ok(p.loops !== last && p.loops >= 2 && p.loops <= 5, tag);
    last = p.loops;
    assert.equal(p.regions.filter(r => r.id >= 0).length, p.rooms, tag);
    assert.ok(inside(p.regions[0],p.entrance) && canStand(p,p.entrance), tag);
    const seen = new Set([p.regions[0]]);
    let edges = 0;
    for (const r of seen) {
      assert.ok(r.x < r.u && r.y < r.v, tag);
      for (const {to,door} of r.doors) {
        assert.ok(canStand(p,door), tag);
        seen.add(to);
        edges++;
      }
    }
    assert.equal(seen.size, p.regions.length, tag);
    assert.equal(edges/2 - seen.size + 1, p.loops, tag);
    const pos = {...p.entrance};
    const start = chase(pos,0);
    assert.equal(start.length, p.rooms, tag);
    const distance = h => Math.hypot(h.x-pos.x,h.y-pos.y);
    const hunters = chase(pos,0.05);
    assert.ok(hunters[0].alert && distance(hunters[0]) < distance(start[0]), tag);
    assert.ok(hunters.every(h => canStand(p,h) && p.regions.some(r => inside(r,h))), tag);
    for (const dest of route(p, pos, center(p.stairs))) {
      move(p, pos, dest.x-pos.x, dest.y-pos.y);
      assert.ok(Math.hypot(pos.x-dest.x,pos.y-dest.y)<0.001, tag);
    }
    assert.ok(inside(p.stairs,pos), tag);
    const again = generate(seed,floor);
    assert.deepEqual(p.walls,again.walls,tag);
  }
}
// Leave the entrance and turn through two doorways. An alerted chaser
// must follow the whole path even when a partition hides the player.
const floor = generate(13,1);
const player = {...floor.entrance};
const dest = center(floor.regions.find(r => r.id === 5));
const waypoints = route(floor,player,dest);
let follower;
for (let frame = 0; frame < 400; frame++) {
  if (waypoints.length) {
    const step = waypoints[0];
    const x = step.x-player.x, y = step.y-player.y;
    const amount = Math.min(1, 0.2 / Math.hypot(x,y));
    move(floor,player,x*amount,y*amount);
    if (amount === 1) waypoints.shift();
  }
  follower = chase(player,1/30)[0];
  assert.ok(canStand(floor,follower) && floor.regions.some(r => inside(r,follower)));
}
assert.ok(Math.hypot(follower.x-player.x,follower.y-player.y) < 2.2);
console.log("Passed layout, collision, chase, stairs and repeatability on", seeds.length*7, "floors.");
