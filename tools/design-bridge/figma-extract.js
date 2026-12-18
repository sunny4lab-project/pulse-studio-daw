// Pulse Design Bridge, Phase 1: Figma extraction script.
//
// Runs inside Figma through the Plugin API (the Figma MCP `use_figma` tool, or the Figma
// desktop plugin console). It only reads the document: it creates, changes and deletes nothing.
// It returns one JSON object, which is saved unchanged as design/figma/snapshot/<frame>.json.
// The generator (tools/design-bridge/generate.py) reads only those saved files, so code
// generation never needs Figma or a network connection.
//
// Set FRAMES below to the frame ids to extract. Output is deterministic for an unchanged
// document: children keep document order, numbers are rounded to 2 decimals, keys are fixed.
//
// Repeated structures: a frame whose children have the same structure as an earlier sibling
// (same types and names below its own name, in the same order, e.g. channel strips) is written as
//   {"template": "<id of first sibling>", "overrides": {...}}
// listing only the properties that differ, node by node in the same order.
const FRAMES = ['3:2', '4:60', '9:7354'];

const r2 = v => Math.round(v * 100) / 100;
const hex = c => '#' + [c.r, c.g, c.b].map(v => Math.round(v * 255).toString(16).padStart(2, '0')).join('');
const varCache = {};
async function varName(alias) {
  if (!alias || !alias.id) return null;
  if (!(alias.id in varCache)) { const v = await figma.variables.getVariableByIdAsync(alias.id); varCache[alias.id] = v ? v.name : alias.id; }
  return varCache[alias.id];
}
async function paint(p) {
  if (p.visible === false) return null;
  const o = { t: p.type };
  if (p.opacity !== undefined && p.opacity !== 1) o.o = r2(p.opacity);
  if (p.type === 'SOLID') { o.c = hex(p.color); const b = p.boundVariables && p.boundVariables.color; if (b) o.v = await varName(b); }
  else if (p.type.startsWith('GRADIENT')) {
    o.stops = []; for (const s of p.gradientStops) { const st = [r2(s.position), hex(s.color), r2(s.color.a)]; const b = s.boundVariables && s.boundVariables.color; if (b) st.push(await varName(b)); o.stops.push(st); }
    o.m = p.gradientTransform.map(row => row.map(r2));
  } else if (p.type === 'IMAGE') { o.hash = p.imageHash; o.scale = p.scaleMode; }
  return o;
}
async function paints(list) { if (!list || list === figma.mixed) return undefined; const out = []; for (const p of list) { const q = await paint(p); if (q) out.push(q); } return out.length ? out : undefined; }
function effects(list) {
  if (!list || !list.length) return undefined;
  const out = list.filter(e => e.visible !== false).map(e => { const o = { t: e.type, rad: r2(e.radius || 0) }; if (e.color) { o.c = hex(e.color); o.a = r2(e.color.a); } if (e.offset) o.off = [r2(e.offset.x), r2(e.offset.y)]; if (e.spread) o.spread = r2(e.spread); return o; });
  return out.length ? out : undefined;
}
async function node(n, ox, oy, depth) {
  const bb = n.absoluteBoundingBox || { x: n.x, y: n.y, width: n.width, height: n.height };
  const o = { id: n.id, type: n.type, name: n.name, box: [r2(bb.x - ox), r2(bb.y - oy), r2(bb.width), r2(bb.height)] };
  if (n.visible === false) o.hidden = true;
  if ('opacity' in n && n.opacity !== 1) o.opacity = r2(n.opacity);
  if ('rotation' in n && Math.abs(n.rotation) > 0.01) o.rotation = r2(n.rotation);
  if ('fills' in n) { const f = await paints(n.fills); if (f) o.fills = f; }
  if ('strokes' in n) { const s = await paints(n.strokes); if (s) { o.strokes = s; o.strokeWeight = n.strokeWeight === figma.mixed ? 'mixed' : r2(n.strokeWeight); o.strokeAlign = n.strokeAlign; } }
  if ('cornerRadius' in n) { if (n.cornerRadius === figma.mixed) o.radius = [n.topLeftRadius, n.topRightRadius, n.bottomRightRadius, n.bottomLeftRadius].map(r2); else if (n.cornerRadius) o.radius = r2(n.cornerRadius); }
  if ('effects' in n) { const e = effects(n.effects); if (e) o.effects = e; }
  if ('constraints' in n && n.constraints) o.constraints = [n.constraints.horizontal, n.constraints.vertical];
  if ('layoutMode' in n && n.layoutMode !== 'NONE') o.layout = { mode: n.layoutMode, gap: r2(n.itemSpacing), pad: [n.paddingTop, n.paddingRight, n.paddingBottom, n.paddingLeft].map(r2), main: n.primaryAxisAlignItems, cross: n.counterAxisAlignItems };
  if ('clipsContent' in n && n.clipsContent) o.clips = true;
  if (n.type === 'INSTANCE') { const m = await n.getMainComponentAsync(); if (m) o.component = { id: m.id, name: m.name }; }
  if (n.type === 'COMPONENT') o.componentKey = n.key;
  if (n.type === 'TEXT') {
    const fn = n.fontName === figma.mixed ? { family: 'mixed', style: 'mixed' } : n.fontName;
    o.text = { chars: n.characters, family: fn.family, style: fn.style, size: n.fontSize === figma.mixed ? 'mixed' : r2(n.fontSize),
      lineHeight: n.lineHeight === figma.mixed ? 'mixed' : (n.lineHeight.unit === 'AUTO' ? 'auto' : [r2(n.lineHeight.value), n.lineHeight.unit]),
      letterSpacing: n.letterSpacing === figma.mixed ? 'mixed' : [r2(n.letterSpacing.value), n.letterSpacing.unit],
      alignH: n.textAlignHorizontal, alignV: n.textAlignVertical, autoResize: n.textAutoResize, case: n.textCase === figma.mixed ? 'mixed' : n.textCase };
  }
  if (n.type === 'VECTOR' || n.type === 'BOOLEAN_OPERATION' || n.type === 'STAR' || n.type === 'POLYGON' || n.type === 'LINE') {
    // Original vector geometry, in the node's own coordinates (0..w, 0..h).
    // Outlined stroke geometry is not stored: vectorPaths plus stroke weight, cap and join is the original.
    if (o.fills) try { o.fillGeometry = n.fillGeometry.map(g => ({ rule: g.windingRule, d: g.data })); } catch (e) {}
    if ('strokeCap' in n) o.strokeCap = n.strokeCap === figma.mixed ? 'mixed' : n.strokeCap;
    if ('strokeJoin' in n) o.strokeJoin = n.strokeJoin === figma.mixed ? 'mixed' : n.strokeJoin;
    if ('vectorPaths' in n) o.vectorPaths = n.vectorPaths.map(p => ({ rule: p.windingRule, d: p.data }));
  }
  if (n.type === 'ELLIPSE' && n.arcData && (n.arcData.endingAngle - n.arcData.startingAngle) < 6.28) o.arc = [r2(n.arcData.startingAngle), r2(n.arcData.endingAngle), r2(n.arcData.innerRadius)];
  if ('children' in n && n.children.length) {
    o.children = [];
    for (const c of n.children) o.children.push(await node(c, ox, oy, depth + 1));
  }
  return o;
}
const shape = n => n.type + ':' + n.name + (n.children ? '[' + n.children.map(shape).join(',') + ']' : '');
// A sibling repeats an earlier one when everything below its own name has the same structure.
const rootShape = n => n.type + '[' + n.children.map(shape).join(',') + ']';
const flat = (n, out = []) => { out.push(n); (n.children || []).forEach(c => flat(c, out)); return out; };
function diff(a, b) {
  // Properties of b that differ from a, for nodes in the same order. Box is relative to the frame's own origin.
  const A = flat(a), B = flat(b), out = {};
  const ax = a.box[0], ay = a.box[1], bx = b.box[0], by = b.box[1];
  for (let i = 0; i < B.length; ++i) {
    const p = A[i], q = B[i], d = {};
    for (const k of Object.keys(q)) {
      if (k === 'children' || k === 'id') continue;
      let qv = q[k], pv = p[k];
      if (k === 'box') { qv = [r2(q.box[0] - bx), r2(q.box[1] - by), q.box[2], q.box[3]]; pv = [r2(p.box[0] - ax), r2(p.box[1] - ay), p.box[2], p.box[3]]; }
      if (JSON.stringify(qv) !== JSON.stringify(pv)) d[k] = qv;
    }
    for (const k of Object.keys(p)) if (!(k in q) && k !== 'children') d[k] = null;
    if (Object.keys(d).length) out[i] = d;
  }
  return { ids: B.map(n => n.id), overrides: out };
}
function dedupe(n) {
  if (!n.children) return n;
  const seen = [];
  n.children = n.children.map(c => {
    if (!c.children) return c;
    const s = rootShape(c), first = seen.find(e => e.s === s);
    if (first) { const d = diff(first.n, c); return { id: c.id, type: c.type, name: c.name, box: c.box, template: first.n.id, ids: d.ids, overrides: d.overrides }; }
    seen.push({ s, n: c }); return c;
  });
  return n;
}

const out = { tool: 'pulse-design-bridge/figma-extract', version: 1, fileKey: figma.fileKey, page: { id: figma.currentPage.id, name: figma.currentPage.name }, frames: [] };
const cols = await figma.variables.getLocalVariableCollectionsAsync();
out.variables = [];
for (const col of cols) {
  const c = { id: col.id, name: col.name, modes: col.modes.map(m => ({ id: m.modeId, name: m.name })), vars: [] };
  for (const id of col.variableIds) {
    const v = await figma.variables.getVariableByIdAsync(id);
    const values = {};
    for (const m of col.modes) { const x = v.valuesByMode[m.modeId]; values[m.name] = (x && typeof x === 'object' && 'r' in x) ? hex(x) + (x.a < 1 ? Math.round(x.a * 255).toString(16).padStart(2, '0') : '') : x; }
    c.vars.push({ id: v.id, name: v.name, type: v.resolvedType, scopes: v.scopes, values });
  }
  out.variables.push(c);
}
for (const id of FRAMES) {
  const f = await figma.getNodeByIdAsync(id);
  const bb = f.absoluteBoundingBox;
  out.frames.push(dedupe(await node(f, bb.x, bb.y, 0)));
}

// FNV-1a 32-bit hash of the UTF-8 bytes of the compact JSON text. assemble.py checks the saved
// snapshot against it, so a snapshot that was copied in parts is byte-identical to this output.
function fnv(text) {
  let h = 0x811c9dc5;
  const byte = b => { h ^= b; h = Math.imul(h, 0x01000193) >>> 0; };
  for (let i = 0; i < text.length; ++i) {
    let c = text.charCodeAt(i);
    if (c >= 0xd800 && c < 0xdc00 && i + 1 < text.length) { c = 0x10000 + ((c - 0xd800) << 10) + (text.charCodeAt(++i) - 0xdc00); }
    if (c < 0x80) byte(c);
    else if (c < 0x800) { byte(0xc0 | (c >> 6)); byte(0x80 | (c & 63)); }
    else if (c < 0x10000) { byte(0xe0 | (c >> 12)); byte(0x80 | ((c >> 6) & 63)); byte(0x80 | (c & 63)); }
    else { byte(0xf0 | (c >> 18)); byte(0x80 | ((c >> 12) & 63)); byte(0x80 | ((c >> 6) & 63)); byte(0x80 | (c & 63)); }
  }
  return h.toString(16).padStart(8, '0');
}
const text = JSON.stringify(out);
out.fnv1a = fnv(text);   // hash of the snapshot text before this key was added

// PART: null returns the whole snapshot. The MCP tool returns limited text, so the snapshot can
// be fetched in parts instead: PART = n (1..4) returns {part, json, fnv1a} for one slice, and
// tools/design-bridge/assemble.py joins the saved parts and checks the hash of the whole.
const PART = null;
if (PART === null) return out;
const mixer = out.frames[1], kids = mixer.children;
const slices = {
  1: { head: { tool: out.tool, version: out.version, fileKey: out.fileKey, page: out.page, variables: out.variables }, frames: [out.frames[0], out.frames[2]] },
  2: { frame: Object.assign({}, mixer, { children: undefined }), children: kids.slice(0, 27) },
  3: { children: kids.slice(27, 34) },
  4: { children: kids.slice(34), whole: out.fnv1a },
};
const json = JSON.stringify(slices[PART]);
return { part: PART, length: json.length, fnv1a: fnv(json), json };
