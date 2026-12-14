"use strict";
const canvas = document.getElementById("game");
const keys = new Set();
const {generate, center, inside, move, route} = Mansion;
const params = new URLSearchParams(location.search);
let seed, floor, plan, player, enemies, scene;
let path = [], last = 0;

function randomSeed() {
  return crypto.getRandomValues(new Uint32Array(1))[0] & 0x7fffffff;
}

function load(s, f) {
  plan = generate(s, f);
  seed = s;
  floor = f;
  player = {...plan.entrance, dx:0, dy:1};
  enemies = Mansion.chase(player,0);
  path = [];
  scene.build(plan);
  draw();
}

function descend() {
  if (!inside(plan.stairs, player)) return;
  if (floor === 7) load(randomSeed(),1);
  else load(seed,floor+1);
}

window.onblur = () => keys.clear();
window.onkeyup = e => keys.delete(e.code);
window.onkeydown = e => {
  if (e.altKey || e.ctrlKey || e.metaKey) return;
  if (e.code.startsWith("Arrow")) e.preventDefault();
  if (e.repeat) return;
  keys.add(e.code);
  if (e.code === "KeyR") load(seed,floor);
  if (e.code === "KeyN") load(randomSeed(),1);
  if (e.code === "KeyE") descend();
};

canvas.onclick = e => {
  const target = scene.ground(e.offsetX,e.offsetY);
  if (!target) return;
  const steps = center(plan.stairs);
  if (inside(plan.stairs,target) || Math.hypot(target.x-steps.x,target.y-steps.y) < 2) {
    if (inside(plan.stairs,player)) { descend(); return; }
    Object.assign(target,steps);
  }
  path = route(plan,player,target);
};

function tick(time) {
  const dt = Math.min(0.05,(time-last)/1000);
  last = time;
  requestAnimationFrame(tick);
  const down = (a,b) => Number(keys.has(a) || keys.has(b));
  let dx = down("KeyD","ArrowRight")-down("KeyA","ArrowLeft");
  let dy = down("KeyW","ArrowUp")-down("KeyS","ArrowDown");
  const speed = 6;
  if (dx || dy) path = [];
  else if (path.length) {
    dx = path[0].x-player.x;
    dy = path[0].y-player.y;
  }
  const distance = Math.hypot(dx,dy);
  let amount = speed * dt;
  if (path.length) amount = Math.min(amount,distance);
  const before = {...player};
  if (distance > 0) {
    player.dx = dx/distance;
    player.dy = dy/distance;
    move(plan,player,player.dx*amount,player.dy*amount);
  }
  enemies = Mansion.chase(player,dt);
  if (path.length && distance <= amount + 0.001) path.shift();
  if (amount > 0 && player.x === before.x && player.y === before.y) path = [];
  draw();
}


function draw() {
  scene.draw(player,enemies);
}

try {
  scene = createScene(canvas);
  let firstSeed = Number(params.get("seed"));
  let firstFloor = Number(params.get("floor"));
  if (!params.has("seed") || !Number.isInteger(firstSeed) || firstSeed < -2147483648 || firstSeed > 2147483647) {
    firstSeed = randomSeed();
  }
  if (!Number.isInteger(firstFloor) || firstFloor < 1 || firstFloor > 7) firstFloor = 1;
  load(firstSeed,firstFloor);
  new ResizeObserver(draw).observe(canvas);
  requestAnimationFrame(tick);
} catch (error) {
  document.body.style.color = "white";
  document.body.textContent = error.message;
  throw error;
}
