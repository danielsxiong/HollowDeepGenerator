// The C++ module is embedded to allow opening index.html directly over file://.
const Mansion = (() => {
  const bytes = Uint8Array.from(atob(globalThis.mansionModule), c => c.charCodeAt(0));
  const core = new WebAssembly.Instance(new WebAssembly.Module(bytes)).exports;
  const radius = 0.45;
  const clamp = (x, low, high) => Math.max(low, Math.min(high, x));
  const center = r => ({ x: (r.x + r.u) / 2, y: (r.y + r.v) / 2 });
  const inside = (r, p) => p.x >= r.x && p.x <= r.u && p.y >= r.y && p.y <= r.v;

  function generate(seed, floor) {
    if (!Number.isInteger(seed) || seed < -2147483648 || seed > 2147483647 ||
        !Number.isInteger(floor) || floor < 1 || floor > 7) throw RangeError("Invalid seed or floor");
    const ptr = core.generate(seed, floor - 1);
    if (!ptr) throw Error("Could not build this plan. Try a different seed.");
    const a = new Float32Array(core.memory.buffer, ptr);
    const [rooms, loops, x, y, stair, exit, n, m] = a;
    let i = 8;
    const regions = Array.from({length: n}, () => ({
      x: a[i++], y: a[i++], u: a[i++], v: a[i++], id: a[i++], doors: []
    }));
    const walls = Array.from({length: m}, () => {
      const [x, y, u, v, shared] = a.subarray(i, i + 5);
      i += 5;
      return { x: Math.min(x,u), y: Math.min(y,v), u: Math.max(x,u), v: Math.max(y,v), shared, cutaway: x < u && !shared };
    });
    const bounds = {
      x: Math.min(...regions.map(r => r.x)), u: Math.max(...regions.map(r => r.u)),
      y: Math.min(...regions.map(r => r.y)), v: Math.max(...regions.map(r => r.v))
    };
    const width = bounds.u - bounds.x, height = bounds.v - bounds.y;
    const area = regions.reduce((sum, r) => sum + (r.u - r.x) * (r.v - r.y), 0);
    const plan = {rooms, loops, entrance: {x,y}, stairs: regions[stair], exit, regions,
                  walls, bounds, width, height, coverage: area / (width * height)};
    connect(plan);
    return plan;
  }

  // Build a navigation graph from physical openings, including offset doors.
  function connect(plan) {
    const partitions = plan.walls.filter(w => w.shared);
    plan.regions.forEach((r, i) => {
      for (let j = 0; j < i; j++) {
        const q = plan.regions[j];
        const x = Math.max(r.x,q.x), u = Math.min(r.u,q.u);
        const y = Math.max(r.y,q.y), v = Math.min(r.v,q.v);
        if (Math.min(u-x,v-y) < -0.001 || Math.max(u-x,v-y) < 1) continue;
        const vertical = u-x < v-y;
        let low = y, high = v;
        if (!vertical) { low = x; high = u; }
        for (const w of partitions) {
          if (vertical && Math.abs(w.x-x) < 0.001 && w.x === w.u) {
            if (Math.abs(w.y-low) < 0.001) low = w.v;
            if (Math.abs(w.v-high) < 0.001) high = w.y;
          } else if (!vertical && Math.abs(w.y-y) < 0.001 && w.y === w.v) {
            if (Math.abs(w.x-low) < 0.001) low = w.u;
            if (Math.abs(w.u-high) < 0.001) high = w.x;
          }
        }
        const mid = (low + high) / 2;
        const door = {x: mid, y: (y+v)/2};
        if (vertical) { door.x = (x+u)/2; door.y = mid; }
        r.doors.push({to:q, door});
        q.doors.push({to:r, door});
      }
    });
  }

  function canStand(plan, p) {
    return plan.walls.every(w => {
      const dx = clamp(p.x, w.x, w.u) - p.x;
      const dy = clamp(p.y, w.y, w.v) - p.y;
      return dx*dx + dy*dy >= radius*radius;
    });
  }

  // Keep every turn clear of the wall ends. A narrow connector can be
  // shorter than the player diameter, so keep its midpoint on the path.
  function route(plan, start, end) {
    const from = plan.regions.find(r => inside(r, start));
    const to = plan.regions.find(r => inside(r, end));
    if (!from || !to) return [];
    const queue = [from], prev = new Map([[from, null]]);
    for (const r of queue) {
      if (r === to) break;
      for (const edge of r.doors) {
        if (prev.has(edge.to)) continue;
        prev.set(edge.to, {r, door:edge.door});
        queue.push(edge.to);
      }
    }
    if (!prev.has(to)) return [];
    const path = [center(to)];
    if (canStand(plan,end)) path.unshift(end);
    for (let r = to; r !== from;) {
      const hop = prev.get(r);
      path.push(approach(r,hop.door), hop.door, approach(hop.r,hop.door), center(hop.r));
      r = hop.r;
    }
    path.reverse();
    // Remove detours whenever a straight segment clears every wall.
    const result = [];
    let p = start;
    for (let i = 0; i < path.length;) {
      let best = i;
      for (let j = i + 1; j < path.length; j++) {
        if (!clear(plan,p,path[j])) break;
        best = j;
      }
      p = path[best];
      result.push(p);
      i = best + 1;
    }
    return result;
  }

  function approach(r, door) {
    const a = Math.min(0.8, (r.u-r.x)/2), b = Math.min(0.8, (r.v-r.y)/2);
    return {x:clamp(door.x,r.x+a,r.u-a), y:clamp(door.y,r.y+b,r.v-b)};
  }

  function clear(plan, p, q) {
    for (const w of plan.walls) {
      let near = 0, far = 1;
      for (const [a,b,min,max] of [[p.x,q.x,w.x,w.u],[p.y,q.y,w.y,w.v]]) {
        if (a === b) {
          if (a < min-radius || a > max+radius) far = -1;
          continue;
        }
        const s = (min-radius-a)/(b-a), t = (max+radius-a)/(b-a);
        near = Math.max(near,Math.min(s,t));
        far = Math.min(far,Math.max(s,t));
      }
      if (near <= far) return false;
    }
    return true;
  }

  function move(plan, p, dx, dy) {
    const steps = Math.ceil(Math.hypot(dx,dy) / 0.22);
    for (let i = 0; i < steps; i++) {
      const x = p.x + dx/steps, y = p.y + dy/steps;
      if (canStand(plan, {x,y})) { p.x = x; p.y = y; continue; }
      if (canStand(plan, {x,y:p.y})) p.x = x;
      if (canStand(plan, {x:p.x,y})) p.y = y;
    }
  }

  function chase(player, dt) {
    const ptr = core.chase(player.x, player.y, dt);
    const data = new Float32Array(core.memory.buffer, ptr);
    let i = 1;
    return Array.from({length:data[0]}, () => ({
      x:data[i++], y:data[i++], dx:data[i++], dy:data[i++], alert:data[i++]
    }));
  }
  return {generate, center, inside, route, canStand, move, chase};
})();
if (typeof module !== "undefined") module.exports = Mansion;
