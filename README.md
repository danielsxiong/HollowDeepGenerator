# Hollow Deep

Explore seven floors of a procedurally generated mansion. The green capsule is the player. Red capsules chase you through doorways and corridors without dealing damage.

## Play

**Unreal Engine 5.9** — Generate project files from `HollowDeepGenerator.uproject`, build Development Editor for Win64, open the project and press Play. The rooms appear at runtime.

**Offline browser** — [Download the ZIP](https://github.com/danielsxiong/HollowDeepGenerator/archive/refs/heads/main.zip), extract it and open `index.html` in a browser with WebGL 2.

Move with **WASD**. Walk onto the green-lit stairs and press **E** to descend. The seventh exit starts a new run. **R** restarts the current floor and **N** starts a new run. In the browser you can also click or tap to walk, then tap the stairs again to descend.

Each run starts with a random seed. To revisit a floor, pass `-Seed=13 -Floor=1` at launch in Unreal or append `?seed=13&floor=1` to the browser address.

## Generation

[Mansion.cpp](Source/HollowDeepGenerator/Mansion.cpp) builds a circuit, grows branches and adds connections until the floor has two to five independent loops. It sizes the rooms, routes corridors between them and subtracts openings from wall edges. The same seed and floor reproduce the same geometry.

[Chase.cpp](Source/HollowDeepGenerator/Chase.cpp) finds the walkable openings between rectangles. When the player enters a new rectangle, one breadth-first search updates the paths for all pursuers. They take a direct route wherever their capsules fit.

The Unreal and browser versions share both C++ files. The browser module is included. After changing the shared code, use Python 3 with Zig 0.13.0 on PATH to rebuild it, then run the tests with Node.js.

```sh
python Web/build.py
node Tests/layout.cjs
```

For the Unreal runtime checks, launch the development game with `-Seed=13 -Floor=1` and run `Automation RunTests Mansion.Play.Collision` in the console.
