// Small WebGL renderer. Coordinates stay in plan metres with Z up.
// Batch static boxes once per floor, then draw the capsules as instances.
function createScene(canvas) {
  const gl = canvas.getContext("webgl2", {antialias:true, alpha:false});
  if (!gl) throw Error("Enable WebGL 2 or use the Unreal build to play.");
  const program = gl.createProgram();
  function attach(type,source) {
    const shader = gl.createShader(type);
    gl.shaderSource(shader,source);
    gl.compileShader(shader);
    if (!gl.getShaderParameter(shader,gl.COMPILE_STATUS)) throw Error(gl.getShaderInfoLog(shader));
    gl.attachShader(program,shader);
  }
  attach(gl.VERTEX_SHADER, `#version 300 es
    layout(location=0) in vec3 vertex;
    layout(location=1) in vec3 normal;
    layout(location=2) in vec3 pos;
    layout(location=3) in vec3 size;
    layout(location=4) in vec3 tint;
    layout(location=5) in vec2 heading;
    layout(location=6) in float kind;
    uniform vec4 camera;
    uniform vec3 projection;
    out vec3 world;
    out vec3 n;
    out vec3 color;
    out vec3 local;
    flat out float surface;
    void main(){
      mat2 rot=mat2(heading.y,-heading.x,heading.x,heading.y);
      vec3 v=vertex*size;
      world=pos+vec3(rot*v.xy,v.z);
      n=vec3(rot*normal.xy,normal.z);
      local=vertex;
      surface=kind;
      color=tint;
      vec3 p=world-camera.xyz;
      float s=projection.y, c=projection.z;
      float depth=camera.w+p.y*c-p.z*s;
      gl_Position=vec4(p.x, (p.y*s+p.z*c)*projection.x, depth*1.0003-0.2,depth);
    }`);
  attach(gl.FRAGMENT_SHADER,`#version 300 es
    precision highp float;
    in vec3 world;
    in vec3 n;
    in vec3 color;
    in vec3 local;
    flat in float surface;
    uniform vec4 lamps[12];
    uniform vec3 colors[12];
    out vec4 pixel;
    void main(){
      vec3 N=normalize(n);
      vec3 light=normalize(vec3(-0.52,0.32,0.86));
      float diffuse=max(dot(N,light),0.);
      vec3 illumination=vec3(.28,.30,.34)+diffuse*vec3(.29,.30,.35);
      for(int i=0;i<12;i++) {
        vec3 delta=lamps[i].xyz-world;
        float d=length(delta);
        float fade=max(0.,1.-d*lamps[i].w);
        illumination+=colors[i]*fade*fade*max(0.,dot(N,delta/max(.01,d)));
      }
      vec3 base=color*illumination;
      if (surface>0.5 && surface<1.5 && N.z>0.9){
        vec2 uv=world.xy/2.5;
        vec2 grid=abs(fract(uv-0.5)-0.5)/max(fwidth(uv),vec2(.001));
        float seams=1.-min(min(grid.x,grid.y),1.);
        base*=1.-0.28*seams;
        base*=1.+0.04*mod(floor(uv.x)+floor(uv.y),2.);
      }
      if (surface>1.5 && surface<2.5){
        float a=1.-smoothstep(.05,.50,length(local.xy));
        pixel=vec4(0.018,0.043,0.07,a*.82);
        return;
      }
      if (surface>2.5){
        float rim=1.-max(0.,dot(N,normalize(vec3(0.,-.5,.866))));
        base+=.23*pow(rim,3.)+.24*pow(max(0.,dot(N,normalize(light+vec3(0.,-.5,.866)))),20.);
      }
      pixel=vec4(base,1.);
    }`);
  gl.linkProgram(program);
  if (!gl.getProgramParameter(program,gl.LINK_STATUS)) throw Error(gl.getProgramInfoLog(program));
  gl.useProgram(program);
  gl.enable(gl.DEPTH_TEST);
  gl.blendFunc(gl.SRC_ALPHA,gl.ONE_MINUS_SRC_ALPHA);
  gl.clearColor(0,0,0,1);
  const lamps = gl.getUniformLocation(program,"lamps[0]");
  const colors = gl.getUniformLocation(program,"colors[0]");
  const positions = new Float32Array(48), intensities = new Float32Array(36);
  const lights = [];
  const camera = gl.getUniformLocation(program,"camera");
  const projection = gl.getUniformLocation(program,"projection");

  function mesh(vertices) {
    const vao=gl.createVertexArray();
    gl.bindVertexArray(vao);
    gl.bindBuffer(gl.ARRAY_BUFFER,gl.createBuffer());
    gl.bufferData(gl.ARRAY_BUFFER,new Float32Array(vertices),gl.STATIC_DRAW);
    for (let i=0;i<2;i++) {
      gl.enableVertexAttribArray(i);
      gl.vertexAttribPointer(i,3,gl.FLOAT,false,24,12*i);
    }
    const buffer=gl.createBuffer();
    gl.bindBuffer(gl.ARRAY_BUFFER,buffer);
    let offset=0, count=0;
    for (const [i,dim] of [3,3,3,2,1].entries()) {
      gl.enableVertexAttribArray(i+2);
      gl.vertexAttribPointer(i+2,dim,gl.FLOAT,false,48,offset);
      gl.vertexAttribDivisor(i+2,1);
      offset+=4*dim;
    }
    return {
      upload(data) {
        gl.bindBuffer(gl.ARRAY_BUFFER,buffer);
        gl.bufferData(gl.ARRAY_BUFFER,new Float32Array(data),gl.DYNAMIC_DRAW);
        count=data.length/12;
      },
      draw() {
        gl.bindVertexArray(vao);
        gl.drawArraysInstanced(gl.TRIANGLES,0,vertices.length/6,count);
      }
    };
  }

  const cube=[];
  for (let axis=0;axis<3;axis++) for (const sign of [-1,1]) {
    const normal=[0,0,0];
    normal[axis]=sign;
    for (const [a,b] of [[0,0],[1,0],[1,1],[0,0],[1,1],[0,1]]) {
      const v=[0,0,0];
      v[axis]=sign*.5;
      v[(axis+1)%3]=a-.5;
      v[(axis+2)%3]=b-.5;
      cube.push(...v,...normal);
    }
  }
  const capsule=[];
  // Two hemispheres joined by a straight, one-metre barrel.
  function ring(row,col) {
    let offset=-.51, angle=(row-8)*Math.PI/16;
    if (row>=9) { offset=.51; angle=(row-9)*Math.PI/16; }
    const a=col*Math.PI/16;
    const x=Math.cos(a)*Math.cos(angle), y=Math.sin(a)*Math.cos(angle), z=Math.sin(angle);
    return [x*.40,y*.40,offset+z*.40,x,y,z];
  }
  for (let r=0;r<17;r++) for (let c=0;c<32;c++) {
    const a=ring(r,c), b=ring(r,c+1), d=ring(r+1,c), e=ring(r+1,c+1);
    capsule.push(...a,...b,...d,...b,...d,...e);
  }
  const blocks=mesh(cube), bodies=mesh(capsule), details=mesh(cube), shadows=mesh(cube);
  let stairs;
  function build(plan) {
    const data=[];
    lights.length=0;
    function light(x,y,z,radius,rgb) {
      lights.push({x,y,pos:[x,y,z,1/radius],rgb});
    }
    function box(x,y,z,w,h,d,color,kind=0) {
      data.push(x,y,z,w,h,d,...color,0,1,kind);
    }
    for (const r of plan.regions) {
      const {x,y}=Mansion.center(r), w=r.u-r.x, h=r.v-r.y;
      if (r===plan.stairs) {
        const door=r.doors[0].door;
        const dx=Math.round((x-door.x)/1.8), dy=Math.round((y-door.y)/1.8);
        stairs={region:r,door,dx,dy};
        for (let i=0;i<6;i++) {
          let length=.48;
          if (i===5) length=1.2;
          const along=i*.48+length/2;
          const top=-.17*(i+1);
          const tint=.92+.06*(i%2);
          box(door.x+along*dx,door.y+along*dy,top/2-.75,
              Math.abs(dx)*length+Math.abs(dy)*2.9,Math.abs(dy)*length+Math.abs(dx)*2.9,
              1.5+top,[.37*tint,.57*tint,.46*tint]);
        }
        for(const sign of [-1,1]) {
          light(door.x-dx*.52+dy*1.63*sign,door.y-dy*.52-dx*1.63*sign,1.02,4.6,[.8,2.2,1.4]);
        }
        light(x,y,.9,5.4,[.55,1.8,1.3]);
        continue;
      }
      if (r.id<0) {
        box(x,y,-.12,w,h,.24,[.37,.28,.22],1);
        if (Math.min(w,h)>=3.65 && Math.max(w,h)>=4.4) light(x,y,2.45,7.2,[.42,.58,1]);
        continue;
      }
      box(x,y,-.12,w,h,.24,[.53,.31,.21],1);
      light(x,y,4.85,15.5,[.95,1.05,1.35]);
      const red=[.66,.17,.16];
      box(x,y,.010,w*.46,h*.46,.006,red);
      box(x,y,.014,w*.42,h*.42,.004,[.89,.68,.43]);
      box(x,y,.018,w*.40,h*.40,.004,red);
      for(const sign of [-1,1]) {
        const ax=x+w*.32*sign, ay=y+h*.3;
        box(ax,ay,.4,.16,.16,.8,[.18,.105,.06]);
        box(ax,ay,.88,.2,.2,.16,[1,.87,.5]);
        light(ax,ay,1.03,5.9,[2.2,1.1,.4]);
      }
    }
    for (const w of plan.walls) {
      const {x,y}=Mansion.center(w), dx=w.u-w.x, dy=w.v-w.y;
      let height=2.22;
      if(w.cutaway) height=.72;
      box(x,y,height/2-.55,dx+.22,dy+.22,height+1.1,[.71,.61,.51]);
      box(x,y,height+.04,dx+.26,dy+.26,.08,[.19,.10,.065]);
      box(x,y,.06,dx+.25,dy+.25,.12,[.19,.10,.065]);
    }
    blocks.upload(data);
  }

  function elevation(p) {
    const {region,door,dx,dy}=stairs;
    if (!Mansion.inside(region,p)) return 0;
    const depth=(p.x-door.x)*dx+(p.y-door.y)*dy;
    return -.17*Math.min(6,1+Math.floor(Math.max(0,depth)/.48));
  }

  let cx,cy,cz,aspect;
  const dist=12, s=Math.sqrt(3)/2, c=.5;
  function draw(player,enemies) {
    const ratio=Math.min(devicePixelRatio,2);
    const w=Math.round(canvas.clientWidth*ratio), h=Math.round(canvas.clientHeight*ratio);
    if (!w || !h) return;
    if (canvas.width!==w || canvas.height!==h) {canvas.width=w; canvas.height=h;}
    gl.viewport(0,0,w,h);
    gl.clear(gl.COLOR_BUFFER_BIT | gl.DEPTH_BUFFER_BIT);
    aspect=w/h;
    cx=player.x; cy=player.y; cz=.96+elevation(player);
    // Keep the nearest lights in the shader as the camera follows the player.
    for(const l of lights) l.distance=(l.x-cx)**2+(l.y-cy)**2;
    lights.sort((a,b)=>a.distance-b.distance);
    for(let i=0;i<Math.min(lights.length,12);i++) {
      positions.set(lights[i].pos,i*4);
      intensities.set(lights[i].rgb,i*3);
    }
    gl.uniform4fv(lamps,positions);
    gl.uniform3fv(colors,intensities);
    gl.uniform4f(camera,cx,cy,cz,dist);
    gl.uniform3f(projection,aspect,s,c);
    blocks.draw();
    const people=[], parts=[], shade=[];
    for (const p of [player,...enemies]) {
      let rgb=[1,.25,.18];
      if (p===player) rgb=[.11,1,.73];
      const {x,y,dx,dy}=p;
      const z=elevation(p);
      people.push(x,y,z+.93,1,1,1,...rgb,dx,dy,3);
      parts.push(x+.36*dx,y+.36*dy,z+1.33,.56,.16,.19,.05,.11,.16,dx,dy,0);
      parts.push(x+.45*dx,y+.45*dy,z+1.33,.31,.03,.07,.95,.99,1,dx,dy,0);
      shade.push(x+.22,y-.15,z+.035,1.85,1.45,.002,0,0,0,0,1,2);
    }
    bodies.upload(people); bodies.draw();
    details.upload(parts); details.draw();
    gl.enable(gl.BLEND);
    shadows.upload(shade); shadows.draw();
    gl.disable(gl.BLEND);
  }

  function ground(x,y) {
    const nx=2*x/canvas.clientWidth-1;
    const ny=(1-2*y/canvas.clientHeight)/aspect;
    if (s-ny*c<=0) return null;
    const dy=(ny*(dist+cz*s)+cz*c)/(s-ny*c);
    return {x:cx+nx*(dist+dy*c+cz*s), y:cy+dy};
  }
  return {build,draw,ground};
}
