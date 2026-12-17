// ---------------------------------------------------------------------------
//  globe.js  --  3-D Earth and object cloud, written in plain WebGL 1
//  (no 3-D library).  Coordinates are Earth-centred inertial (km), Z = north.
//  The Earth mesh is rotated by the sidereal angle so the surface lines up
//  with the inertial positions coming from the C++ core.
// ---------------------------------------------------------------------------
const EARTH_R = 6378.137;

const M4 = {
  mul(a, b) {
    const o = new Float32Array(16);
    for (let c = 0; c < 4; c++)
      for (let r = 0; r < 4; r++) {
        let s = 0;
        for (let k = 0; k < 4; k++) s += a[k * 4 + r] * b[c * 4 + k];
        o[c * 4 + r] = s;
      }
    return o;
  },
  perspective(fovy, aspect, near, far) {
    const f = 1 / Math.tan(fovy / 2), nf = 1 / (near - far);
    return new Float32Array([f / aspect, 0, 0, 0, 0, f, 0, 0, 0, 0, (far + near) * nf, -1, 0, 0, 2 * far * near * nf, 0]);
  },
  lookAt(e, c, u) {
    let zx = e[0] - c[0], zy = e[1] - c[1], zz = e[2] - c[2];
    let l = Math.hypot(zx, zy, zz); zx /= l; zy /= l; zz /= l;
    let xx = u[1] * zz - u[2] * zy, xy = u[2] * zx - u[0] * zz, xz = u[0] * zy - u[1] * zx;
    l = Math.hypot(xx, xy, xz); xx /= l; xy /= l; xz /= l;
    const yx = zy * xz - zz * xy, yy = zz * xx - zx * xz, yz = zx * xy - zy * xx;
    return new Float32Array([xx, yx, zx, 0, xy, yy, zy, 0, xz, yz, zz, 0,
      -(xx * e[0] + xy * e[1] + xz * e[2]), -(yx * e[0] + yy * e[1] + yz * e[2]), -(zx * e[0] + zy * e[1] + zz * e[2]), 1]);
  }
};

const VS_EARTH = `
attribute vec3 a_pos;
uniform mat4 u_vp; uniform float u_gmst; uniform float u_radius;
varying vec3 v_body; varying vec3 v_world;
void main(){
  v_body = a_pos;
  float c = cos(u_gmst), s = sin(u_gmst);
  v_world = vec3(c*a_pos.x - s*a_pos.y, s*a_pos.x + c*a_pos.y, a_pos.z);
  gl_Position = u_vp * vec4(v_world * u_radius, 1.0);
}`;
const FS_EARTH = `
precision highp float;
uniform sampler2D u_tex; uniform float u_hasTex; uniform vec3 u_sun; uniform vec3 u_cam;
varying vec3 v_body; varying vec3 v_world;
const float PI = 3.14159265;
void main(){
  vec3 b = normalize(v_body);
  float lon = atan(b.y, b.x), lat = asin(clamp(b.z, -1.0, 1.0));
  vec3 N = normalize(v_world);
  float ndl = dot(N, u_sun);
  float day = smoothstep(-0.18, 0.22, ndl);
  vec3 base;
  if (u_hasTex > 0.5) {
    base = texture2D(u_tex, vec2(lon/(2.0*PI) + 0.5, lat/PI + 0.5)).rgb;
  } else {
    float g = 0.5 + 0.5*b.z;
    base = mix(vec3(0.02,0.07,0.16), vec3(0.05,0.17,0.32), g);
    float gl = abs(fract(lon*24.0/(2.0*PI) + 0.5) - 0.5);
    float gt = abs(fract(lat*12.0/PI + 0.5) - 0.5);
    float line = 1.0 - smoothstep(0.0, 0.045, min(gl*(1.0/max(cos(lat),0.25)), gt));
    base += vec3(0.10,0.28,0.45) * line * 0.9;
  }
  vec3 V = normalize(u_cam - v_world * 6378.137);
  float rim = pow(1.0 - max(dot(N, V), 0.0), 3.0);
  vec3 col = base * (0.10 + 1.0*day) + vec3(0.02,0.04,0.09) * (1.0-day);
  col += vec3(0.25,0.55,1.0) * rim * (0.35 + 0.65*day);
  gl_FragColor = vec4(col, 1.0);
}`;
const VS_PTS = `
attribute vec3 a_pos; attribute vec4 a_col; attribute float a_size;
uniform mat4 u_vp; uniform float u_dpr; uniform float u_k;
varying vec4 v_col;
void main(){
  gl_Position = u_vp * vec4(a_pos, 1.0);
  v_col = a_col;
  gl_PointSize = a_size * u_dpr * clamp(u_k / gl_Position.w, 0.7, 2.0);
}`;
const FS_PTS = `
precision mediump float;
varying vec4 v_col;
void main(){
  float d = length(gl_PointCoord - 0.5);
  if (d > 0.5) discard;
  gl_FragColor = vec4(v_col.rgb, v_col.a * (1.0 - smoothstep(0.25, 0.5, d)));
}`;
const VS_LINE = `
attribute vec3 a_pos; uniform mat4 u_vp;
void main(){ gl_Position = u_vp * vec4(a_pos, 1.0); }`;
const FS_LINE = `
precision mediump float; uniform vec4 u_color;
void main(){ gl_FragColor = u_color; }`;

// colours by orbit class (LEO, MEO, GEO, HEO) - the same as the legend
const CLASS_RGB = [[79, 209, 255], [255, 196, 70], [177, 120, 255], [255, 96, 96]];

class Globe {
  constructor(canvas) {
    this.canvas = canvas;
    const gl = canvas.getContext("webgl", { antialias: true, alpha: false });
    if (!gl) throw new Error("WebGL is not available in this browser.");
    this.gl = gl;
    this.yaw = 0.6; this.pitch = 0.45; this.dist = 21000;
    this.gmst = 0; this.sun = [1, 0, 0];
    this.n = 0; this.posBuf = null; this.autoRotate = true; this.lastInput = 0;
    this.selected = -1; this.pathCount = 0; this.link = null; this.markers = [];
    this.hasTex = false;
    this.prog = {
      earth: this.program(VS_EARTH, FS_EARTH),
      pts: this.program(VS_PTS, FS_PTS),
      line: this.program(VS_LINE, FS_LINE)
    };
    this.buildSphere();
    this.buildStars();
    this.buf = { pos: gl.createBuffer(), col: gl.createBuffer(), size: gl.createBuffer(), path: gl.createBuffer(),
                 link: gl.createBuffer(), mark: gl.createBuffer(), markCol: gl.createBuffer(), markSize: gl.createBuffer() };
    this.tex = gl.createTexture();
    this.bindInput();
    this.resize();
    window.addEventListener("resize", () => this.resize());
  }

  program(vs, fs) {
    const gl = this.gl;
    const mk = (type, src) => {
      const s = gl.createShader(type);
      gl.shaderSource(s, src); gl.compileShader(s);
      if (!gl.getShaderParameter(s, gl.COMPILE_STATUS)) throw new Error(gl.getShaderInfoLog(s));
      return s;
    };
    const p = gl.createProgram();
    gl.attachShader(p, mk(gl.VERTEX_SHADER, vs));
    gl.attachShader(p, mk(gl.FRAGMENT_SHADER, fs));
    gl.linkProgram(p);
    if (!gl.getProgramParameter(p, gl.LINK_STATUS)) throw new Error(gl.getProgramInfoLog(p));
    const loc = {};
    const na = gl.getProgramParameter(p, gl.ACTIVE_ATTRIBUTES), nu = gl.getProgramParameter(p, gl.ACTIVE_UNIFORMS);
    for (let i = 0; i < na; i++) { const a = gl.getActiveAttrib(p, i); loc[a.name] = gl.getAttribLocation(p, a.name); }
    for (let i = 0; i < nu; i++) { const u = gl.getActiveUniform(p, i); loc[u.name] = gl.getUniformLocation(p, u.name); }
    return { p, loc };
  }

  buildSphere() {
    const gl = this.gl, LAT = 48, LON = 96, v = [], idx = [];
    for (let i = 0; i <= LAT; i++) {
      const la = -Math.PI / 2 + Math.PI * i / LAT;
      for (let j = 0; j <= LON; j++) {
        const lo = -Math.PI + 2 * Math.PI * j / LON;
        v.push(Math.cos(la) * Math.cos(lo), Math.cos(la) * Math.sin(lo), Math.sin(la));
      }
    }
    for (let i = 0; i < LAT; i++)
      for (let j = 0; j < LON; j++) {
        const a = i * (LON + 1) + j, b = a + LON + 1;
        idx.push(a, b, a + 1, b, b + 1, a + 1);
      }
    this.sphereVB = gl.createBuffer(); gl.bindBuffer(gl.ARRAY_BUFFER, this.sphereVB);
    gl.bufferData(gl.ARRAY_BUFFER, new Float32Array(v), gl.STATIC_DRAW);
    this.sphereIB = gl.createBuffer(); gl.bindBuffer(gl.ELEMENT_ARRAY_BUFFER, this.sphereIB);
    gl.bufferData(gl.ELEMENT_ARRAY_BUFFER, new Uint16Array(idx), gl.STATIC_DRAW);
    this.sphereCount = idx.length;
  }

  buildStars() {
    const gl = this.gl, n = 1600, pos = new Float32Array(n * 3), col = new Uint8Array(n * 4), size = new Float32Array(n);
    let s = 12345;
    const rnd = () => { s = (s * 1664525 + 1013904223) >>> 0; return s / 4294967296; };
    for (let i = 0; i < n; i++) {
      const z = 2 * rnd() - 1, a = 2 * Math.PI * rnd(), r = Math.sqrt(1 - z * z), R = 900000;
      pos.set([R * r * Math.cos(a), R * r * Math.sin(a), R * z], i * 3);
      const b = 90 + 150 * rnd();
      col.set([b, b, Math.min(255, b + 30), 255], i * 4);
      size[i] = rnd() < 0.08 ? 2.2 : 1.1;
    }
    this.starN = n;
    this.starBuf = { pos: gl.createBuffer(), col: gl.createBuffer(), size: gl.createBuffer() };
    gl.bindBuffer(gl.ARRAY_BUFFER, this.starBuf.pos); gl.bufferData(gl.ARRAY_BUFFER, pos, gl.STATIC_DRAW);
    gl.bindBuffer(gl.ARRAY_BUFFER, this.starBuf.col); gl.bufferData(gl.ARRAY_BUFFER, col, gl.STATIC_DRAW);
    gl.bindBuffer(gl.ARRAY_BUFFER, this.starBuf.size); gl.bufferData(gl.ARRAY_BUFFER, size, gl.STATIC_DRAW);
  }

  // Try the given image URLs one after the other; the procedural globe stays if all fail.
  loadTexture(urls, onDone) {
    const gl = this.gl;
    const tryNext = (i) => {
      if (i >= urls.length) { if (onDone) onDone(false); return; }
      const img = new Image();
      img.crossOrigin = "anonymous";
      img.onload = () => {
        try {
          gl.bindTexture(gl.TEXTURE_2D, this.tex);
          gl.pixelStorei(gl.UNPACK_FLIP_Y_WEBGL, true);
          gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGB, gl.RGB, gl.UNSIGNED_BYTE, img);
          gl.pixelStorei(gl.UNPACK_FLIP_Y_WEBGL, false);
          gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, gl.LINEAR);
          gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MAG_FILTER, gl.LINEAR);
          gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_S, gl.CLAMP_TO_EDGE);
          gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_T, gl.CLAMP_TO_EDGE);
          this.hasTex = true;
          if (onDone) onDone(true);
        } catch (e) { tryNext(i + 1); }
      };
      img.onerror = () => tryNext(i + 1);
      img.src = urls[i];
    };
    tryNext(0);
  }

  // ---- data -----------------------------------------------------------------
  setData(d) {  // d = {n, pos, flags}
    const gl = this.gl;
    this.n = d.n;
    this.pos = d.pos;
    this.flags = d.flags;
    this.ids = d.ids;
    const col = new Uint8Array(d.n * 4), size = new Float32Array(d.n);
    for (let i = 0; i < d.n; i++) {
      const f = d.flags[i], type = f & 3, cls = f >> 3, c = CLASS_RGB[cls] || CLASS_RGB[0];
      col.set([c[0], c[1], c[2], type === 1 ? 200 : 255], i * 4);
      size[i] = type === 0 ? 2.6 : type === 2 ? 2.4 : 1.9;
    }
    gl.bindBuffer(gl.ARRAY_BUFFER, this.buf.pos); gl.bufferData(gl.ARRAY_BUFFER, d.pos, gl.DYNAMIC_DRAW);
    gl.bindBuffer(gl.ARRAY_BUFFER, this.buf.col); gl.bufferData(gl.ARRAY_BUFFER, col, gl.STATIC_DRAW);
    gl.bindBuffer(gl.ARRAY_BUFFER, this.buf.size); gl.bufferData(gl.ARRAY_BUFFER, size, gl.STATIC_DRAW);
    this.selected = -1;
  }
  updatePositions(pos) {
    this.pos = pos;
    const gl = this.gl;
    gl.bindBuffer(gl.ARRAY_BUFFER, this.buf.pos);
    gl.bufferSubData(gl.ARRAY_BUFFER, 0, pos);
  }
  indexOfId(id) { return this.ids ? this.ids.indexOf(id) : -1; }
  setPath(arr) {
    const gl = this.gl;
    this.pathCount = arr ? arr.length / 3 : 0;
    if (arr) { gl.bindBuffer(gl.ARRAY_BUFFER, this.buf.path); gl.bufferData(gl.ARRAY_BUFFER, arr, gl.DYNAMIC_DRAW); }
  }
  setMarkers(points, rgba, size) {  // points: array of [x,y,z]
    const gl = this.gl;
    this.markers = points;
    if (!points.length) return;
    const p = new Float32Array(points.flat()), c = new Uint8Array(points.length * 4), s = new Float32Array(points.length);
    for (let i = 0; i < points.length; i++) { c.set(rgba, i * 4); s[i] = size; }
    gl.bindBuffer(gl.ARRAY_BUFFER, this.buf.mark); gl.bufferData(gl.ARRAY_BUFFER, p, gl.DYNAMIC_DRAW);
    gl.bindBuffer(gl.ARRAY_BUFFER, this.buf.markCol); gl.bufferData(gl.ARRAY_BUFFER, c, gl.STATIC_DRAW);
    gl.bindBuffer(gl.ARRAY_BUFFER, this.buf.markSize); gl.bufferData(gl.ARRAY_BUFFER, s, gl.STATIC_DRAW);
  }
  setLink(a, b) {
    this.link = a && b ? new Float32Array([...a, ...b]) : null;
    if (this.link) { const gl = this.gl; gl.bindBuffer(gl.ARRAY_BUFFER, this.buf.link); gl.bufferData(gl.ARRAY_BUFFER, this.link, gl.DYNAMIC_DRAW); }
  }
  setTime(unixMin) {
    // Greenwich mean sidereal time (radians) from the Unix time
    const jd = unixMin / 1440 + 2440587.5, d = jd - 2451545.0;
    this.gmst = ((280.46061837 + 360.98564736629 * d) % 360 + 360) % 360 * Math.PI / 180;
    // low-precision Sun direction (equatorial inertial frame)
    const L = (280.460 + 0.9856474 * d) * Math.PI / 180, g = (357.528 + 0.9856003 * d) * Math.PI / 180;
    const lam = L + (1.915 * Math.sin(g) + 0.020 * Math.sin(2 * g)) * Math.PI / 180, eps = 23.439 * Math.PI / 180;
    this.sun = [Math.cos(lam), Math.cos(eps) * Math.sin(lam), Math.sin(eps) * Math.sin(lam)];
  }

  // ---- camera / interaction -------------------------------------------------
  eye() {
    const cp = Math.cos(this.pitch);
    return [this.dist * cp * Math.cos(this.yaw), this.dist * cp * Math.sin(this.yaw), this.dist * Math.sin(this.pitch)];
  }
  viewProj() {
    const w = this.canvas.width, h = this.canvas.height;
    const proj = M4.perspective(0.8, w / h, Math.max(200, this.dist - 15000), 2e6);
    return M4.mul(proj, M4.lookAt(this.eye(), [0, 0, 0], [0, 0, 1]));
  }
  bindInput() {
    const c = this.canvas;
    let drag = null, pinch = 0, moved = 0;
    const touch = () => { this.lastInput = performance.now(); };
    c.addEventListener("pointerdown", (e) => { c.setPointerCapture(e.pointerId); drag = { x: e.clientX, y: e.clientY }; moved = 0; touch(); });
    c.addEventListener("pointermove", (e) => {
      if (!drag || pinch) return;
      const dx = e.clientX - drag.x, dy = e.clientY - drag.y;
      moved += Math.abs(dx) + Math.abs(dy);
      drag = { x: e.clientX, y: e.clientY };
      const k = 0.005 * Math.min(1, this.dist / 20000 + 0.2);
      this.yaw -= dx * k * 1.3; this.pitch = Math.max(-1.45, Math.min(1.45, this.pitch + dy * k * 1.3));
      touch();
    });
    c.addEventListener("pointerup", (e) => {
      if (drag && moved < 5 && this.onClick) {
        const r = c.getBoundingClientRect();
        this.onClick((e.clientX - r.left) * (c.width / r.width), (e.clientY - r.top) * (c.height / r.height));
      }
      drag = null;
    });
    c.addEventListener("wheel", (e) => {
      e.preventDefault();
      this.dist = Math.max(8500, Math.min(240000, this.dist * Math.exp(e.deltaY * 0.0012)));
      touch();
    }, { passive: false });
    c.addEventListener("touchstart", (e) => { if (e.touches.length === 2) pinch = Math.hypot(e.touches[0].clientX - e.touches[1].clientX, e.touches[0].clientY - e.touches[1].clientY); }, { passive: true });
    c.addEventListener("touchmove", (e) => {
      if (e.touches.length === 2 && pinch) {
        const d = Math.hypot(e.touches[0].clientX - e.touches[1].clientX, e.touches[0].clientY - e.touches[1].clientY);
        this.dist = Math.max(8500, Math.min(240000, this.dist * pinch / d)); pinch = d; touch();
      }
    }, { passive: true });
    c.addEventListener("touchend", () => { pinch = 0; }, { passive: true });
  }
  resize() {
    const dpr = Math.min(window.devicePixelRatio || 1, 2), c = this.canvas;
    const w = Math.max(2, Math.floor(c.clientWidth * dpr)), h = Math.max(2, Math.floor(c.clientHeight * dpr));
    if (c.width !== w || c.height !== h) { c.width = w; c.height = h; }
    this.dpr = dpr;
  }
  // nearest visible object to a canvas pixel (or -1)
  pick(px, py) {
    if (!this.pos) return -1;
    const vp = this.viewProj(), w = this.canvas.width, h = this.canvas.height, eye = this.eye();
    let best = -1, bestD = (12 * this.dpr) ** 2;
    for (let i = 0; i < this.n; i++) {
      const x = this.pos[i * 3], y = this.pos[i * 3 + 1], z = this.pos[i * 3 + 2];
      const cw = vp[3] * x + vp[7] * y + vp[11] * z + vp[15];
      if (cw <= 0) continue;
      const sx = (vp[0] * x + vp[4] * y + vp[8] * z + vp[12]) / cw, sy = (vp[1] * x + vp[5] * y + vp[9] * z + vp[13]) / cw;
      const X = (sx * 0.5 + 0.5) * w, Y = (1 - (sy * 0.5 + 0.5)) * h;
      const d = (X - px) ** 2 + (Y - py) ** 2;
      if (d >= bestD) continue;
      // hidden behind the Earth?  ray eye -> point against the sphere
      const dx = x - eye[0], dy = y - eye[1], dz = z - eye[2], L = Math.hypot(dx, dy, dz);
      const ux = dx / L, uy = dy / L, uz = dz / L;
      const b = eye[0] * ux + eye[1] * uy + eye[2] * uz;
      const c = eye[0] ** 2 + eye[1] ** 2 + eye[2] ** 2 - EARTH_R * EARTH_R;
      const disc = b * b - c;
      if (disc > 0) { const t0 = -b - Math.sqrt(disc); if (t0 > 0 && t0 < L - 1) continue; }
      best = i; bestD = d;
    }
    return best;
  }

  // ---- drawing ----------------------------------------------------------------
  attrib(buf, loc, size, type, normalized) {
    const gl = this.gl;
    gl.bindBuffer(gl.ARRAY_BUFFER, buf);
    gl.enableVertexAttribArray(loc);
    gl.vertexAttribPointer(loc, size, type, !!normalized, 0, 0);
  }
  drawPoints(P, vp, pos, col, size, count) {
    const gl = this.gl;
    gl.useProgram(P.p);
    gl.uniformMatrix4fv(P.loc.u_vp, false, vp);
    gl.uniform1f(P.loc.u_dpr, this.dpr);
    gl.uniform1f(P.loc.u_k, 21000);
    this.attrib(pos, P.loc.a_pos, 3, gl.FLOAT);
    this.attrib(col, P.loc.a_col, 4, gl.UNSIGNED_BYTE, true);
    this.attrib(size, P.loc.a_size, 1, gl.FLOAT);
    gl.drawArrays(gl.POINTS, 0, count);
  }
  drawLine(vp, buf, count, mode, rgba) {
    const gl = this.gl, P = this.prog.line;
    gl.useProgram(P.p);
    gl.uniformMatrix4fv(P.loc.u_vp, false, vp);
    gl.uniform4fv(P.loc.u_color, rgba);
    this.attrib(buf, P.loc.a_pos, 3, gl.FLOAT);
    gl.drawArrays(mode, 0, count);
  }
  render(now) {
    const gl = this.gl;
    this.resize();
    if (this.autoRotate && now - this.lastInput > 4000) this.yaw += 0.0009;
    gl.viewport(0, 0, this.canvas.width, this.canvas.height);
    gl.clearColor(0.016, 0.024, 0.047, 1);
    gl.clear(gl.COLOR_BUFFER_BIT | gl.DEPTH_BUFFER_BIT);
    const vp = this.viewProj(), eye = this.eye();

    gl.enable(gl.BLEND); gl.blendFunc(gl.SRC_ALPHA, gl.ONE_MINUS_SRC_ALPHA);
    gl.disable(gl.DEPTH_TEST);
    this.drawPoints(this.prog.pts, vp, this.starBuf.pos, this.starBuf.col, this.starBuf.size, this.starN);

    gl.enable(gl.DEPTH_TEST); gl.depthFunc(gl.LEQUAL);
    const E = this.prog.earth;
    gl.useProgram(E.p);
    gl.uniformMatrix4fv(E.loc.u_vp, false, vp);
    gl.uniform1f(E.loc.u_gmst, this.gmst);
    gl.uniform1f(E.loc.u_radius, EARTH_R);
    gl.uniform1f(E.loc.u_hasTex, this.hasTex ? 1 : 0);
    gl.uniform3fv(E.loc.u_sun, this.sun);
    gl.uniform3fv(E.loc.u_cam, eye);
    gl.activeTexture(gl.TEXTURE0); gl.bindTexture(gl.TEXTURE_2D, this.tex); gl.uniform1i(E.loc.u_tex, 0);
    this.attrib(this.sphereVB, E.loc.a_pos, 3, gl.FLOAT);
    gl.bindBuffer(gl.ELEMENT_ARRAY_BUFFER, this.sphereIB);
    gl.drawElements(gl.TRIANGLES, this.sphereCount, gl.UNSIGNED_SHORT, 0);

    gl.depthMask(false);
    if (this.n) this.drawPoints(this.prog.pts, vp, this.buf.pos, this.buf.col, this.buf.size, this.n);
    if (this.pathCount > 1) this.drawLine(vp, this.buf.path, this.pathCount, gl.LINE_STRIP, [0.4, 0.9, 1, 0.9]);
    if (this.link) this.drawLine(vp, this.buf.link, 2, gl.LINES, [1, 0.35, 0.35, 1]);
    if (this.markers.length) this.drawPoints(this.prog.pts, vp, this.buf.mark, this.buf.markCol, this.buf.markSize, this.markers.length);
    gl.depthMask(true);
  }
}
