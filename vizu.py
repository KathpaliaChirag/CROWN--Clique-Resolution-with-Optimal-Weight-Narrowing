#!/usr/bin/env python3
"""
Graph visualizer for Budgeted Maximum Weight Clique inputs.

Generates a self-contained interactive HTML file with:
  - Force-directed graph layout
  - Click nodes to select/deselect them
  - Type space-separated vertex IDs to select them directly
  - Selected nodes + their shared edges are highlighted
  - Panel shows: selected vertices, total profit, total cost, budget status,
    and whether the selection forms a valid clique
  - Hover tooltip with vertex profit/cost info

Usage:
  python3 visualize.py input.txt
  python3 visualize.py input.txt --out graph.html
  python3 visualize.py input.txt --out graph.html --open   # auto-open in browser
"""

import argparse
import json
import os
import sys
import webbrowser

def parse_input(path):
    with open(path) as f:
        tokens = f.read().split()
    idx = 0
    N, E, B = int(tokens[idx]), int(tokens[idx+1]), int(tokens[idx+2])
    idx += 3
    profit, cost = [], []
    for _ in range(N):
        profit.append(int(tokens[idx]))
        cost.append(int(tokens[idx+1]))
        idx += 2
    edges = []
    for _ in range(E):
        u, v = int(tokens[idx]), int(tokens[idx+1])
        idx += 2
        edges.append((u, v))
    return N, E, B, profit, cost, edges

def build_html(N, E, B, profit, cost, edges, input_filename):
    nodes = [{"id": i, "profit": profit[i], "cost": cost[i]} for i in range(N)]
    links = [{"source": u, "target": v} for u, v in edges]

    nodes_json = json.dumps(nodes)
    links_json = json.dumps(links)

    return f"""<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="UTF-8">
<title>Clique Visualizer — {input_filename}</title>
<script src="https://cdnjs.cloudflare.com/ajax/libs/d3/7.8.5/d3.min.js"></script>
<style>
  * {{ box-sizing: border-box; margin: 0; padding: 0; }}
  body {{ font-family: system-ui, sans-serif; background: #0f1117; color: #e2e8f0; display: flex; height: 100vh; overflow: hidden; }}

  #sidebar {{
    width: 280px; min-width: 280px; background: #1a1d27; border-right: 1px solid #2d3148;
    display: flex; flex-direction: column; padding: 16px; gap: 14px; overflow-y: auto;
  }}

  #sidebar h1 {{ font-size: 15px; font-weight: 600; color: #a5b4fc; letter-spacing: 0.02em; }}
  #sidebar .subtitle {{ font-size: 12px; color: #64748b; margin-top: 2px; }}

  .stat-row {{ display: flex; justify-content: space-between; align-items: center; font-size: 13px; }}
  .stat-label {{ color: #94a3b8; }}
  .stat-val {{ font-weight: 600; color: #e2e8f0; }}

  .divider {{ border: none; border-top: 1px solid #2d3148; }}

  #status-box {{
    border-radius: 8px; padding: 12px; font-size: 13px; line-height: 1.6;
    background: #12151f; border: 1px solid #2d3148;
  }}
  #status-box.valid   {{ border-color: #22c55e; background: #0d2318; }}
  #status-box.invalid {{ border-color: #ef4444; background: #200f0f; }}
  #status-box.over    {{ border-color: #f59e0b; background: #1f1600; }}

  .status-title {{ font-weight: 700; font-size: 14px; margin-bottom: 6px; }}
  .valid   .status-title {{ color: #4ade80; }}
  .invalid .status-title {{ color: #f87171; }}
  .over    .status-title {{ color: #fbbf24; }}

  #selected-list {{ font-size: 12px; color: #94a3b8; max-height: 120px; overflow-y: auto; }}
  #selected-list span {{
    display: inline-block; margin: 2px; padding: 2px 7px;
    background: #2d3148; border-radius: 4px; color: #c7d2fe;
  }}

  button#clear-btn {{
    width: 100%; padding: 8px; border-radius: 6px; border: 1px solid #3730a3;
    background: #1e1b4b; color: #a5b4fc; font-size: 13px; cursor: pointer;
    transition: background 0.15s;
  }}
  button#clear-btn:hover {{ background: #312e81; }}

  .legend-row {{ display: flex; align-items: center; gap: 8px; font-size: 12px; color: #94a3b8; }}
  .legend-dot {{ width: 12px; height: 12px; border-radius: 50%; flex-shrink: 0; }}

  #hint {{ font-size: 11px; color: #475569; line-height: 1.5; }}

  #canvas {{ flex: 1; position: relative; }}
  svg {{ width: 100%; height: 100%; }}

  .node circle {{
    cursor: pointer;
    stroke-width: 2;
    transition: r 0.15s;
  }}
  .node text {{ pointer-events: none; font-size: 11px; fill: #e2e8f0; text-anchor: middle; dominant-baseline: central; }}
  .node .label-sub {{ font-size: 9px; fill: #94a3b8; }}

  .link {{ stroke: #334155; stroke-width: 1.5; stroke-opacity: 0.6; }}
  .link.highlighted {{ stroke: #818cf8; stroke-width: 2.5; stroke-opacity: 1; }}
  .link.clique-edge  {{ stroke: #4ade80; stroke-width: 3;   stroke-opacity: 1; }}

  .tooltip {{
    position: absolute; background: #1e2235; border: 1px solid #3730a3;
    border-radius: 6px; padding: 8px 12px; font-size: 12px; pointer-events: none;
    opacity: 0; transition: opacity 0.1s; color: #e2e8f0; line-height: 1.7;
    box-shadow: 0 4px 16px rgba(0,0,0,0.5);
  }}

  /* ── vertex input box ── */
  .input-label {{
    font-size: 12px; color: #94a3b8; font-weight: 600; margin-bottom: 4px;
  }}
  #vertex-input-wrap {{
    display: flex; gap: 6px; align-items: stretch;
  }}
  #vertex-input {{
    flex: 1; background: #12151f; border: 1px solid #2d3148; border-radius: 6px;
    color: #e2e8f0; font-size: 12px; padding: 6px 8px; outline: none;
    transition: border-color 0.15s; font-family: monospace;
  }}
  #vertex-input:focus {{ border-color: #6366f1; }}
  #vertex-input.input-error {{ border-color: #ef4444; }}
  #vertex-input-go {{
    padding: 6px 10px; border-radius: 6px; border: 1px solid #3730a3;
    background: #1e1b4b; color: #a5b4fc; font-size: 12px; cursor: pointer;
    white-space: nowrap; transition: background 0.15s;
  }}
  #vertex-input-go:hover {{ background: #312e81; }}
  #input-error-msg {{
    font-size: 11px; color: #f87171; min-height: 14px;
  }}
</style>
</head>
<body>

<div id="sidebar">
  <div>
    <h1>Clique Visualizer</h1>
    <div class="subtitle">{input_filename}</div>
  </div>

  <hr class="divider">

  <div class="stat-row"><span class="stat-label">Vertices (N)</span><span class="stat-val">{N}</span></div>
  <div class="stat-row"><span class="stat-label">Edges (E)</span><span class="stat-val">{E}</span></div>
  <div class="stat-row"><span class="stat-label">Budget (B)</span><span class="stat-val">{B}</span></div>

  <hr class="divider">

  <!-- ── vertex input ── -->
  <div class="input-label">SELECT BY ID</div>
  <div id="vertex-input-wrap">
    <input id="vertex-input" type="text" placeholder="e.g. 0 3 7 12" spellcheck="false" />
    <button id="vertex-input-go">Go</button>
  </div>
  <div id="input-error-msg"></div>

  <hr class="divider">

  <div style="font-size:12px;color:#94a3b8;font-weight:600;">SELECTED NODES</div>
  <div id="selected-list"><span style="color:#475569;font-style:italic">none</span></div>

  <div id="status-box">
    <div class="status-title">No selection</div>
    <div id="status-body" style="color:#64748b">Click nodes to select them.</div>
  </div>

  <button id="clear-btn">Clear selection</button>

  <hr class="divider">

  <div style="font-size:12px;color:#94a3b8;font-weight:600;">LEGEND</div>
  <div class="legend-row"><div class="legend-dot" style="background:#6366f1"></div>Unselected</div>
  <div class="legend-row"><div class="legend-dot" style="background:#f59e0b"></div>Selected</div>
  <div class="legend-row"><div class="legend-dot" style="background:#4ade80;border:2px solid #16a34a"></div>Valid clique</div>
  <div class="legend-row"><div class="legend-dot" style="background:#f87171;border:2px solid #dc2626"></div>Not a clique / over budget</div>
  <div class="legend-row">
    <div style="width:28px;height:3px;background:#4ade80;border-radius:2px;flex-shrink:0"></div>
    Clique edge
  </div>
  <div class="legend-row">
    <div style="width:28px;height:3px;background:#818cf8;border-radius:2px;flex-shrink:0"></div>
    Highlighted edge
  </div>

  <hr class="divider">

  <div id="hint" class="hint">
    <b style="color:#64748b">Tips:</b><br>
    • Type space-separated IDs in the box above<br>
    • Click a node to select / deselect<br>
    • Drag nodes to rearrange<br>
    • Scroll to zoom<br>
    • Drag background to pan
  </div>
</div>

<div id="canvas">
  <div class="tooltip" id="tooltip"></div>
</div>

<script>
const N = {N};
const B = {B};
const nodesData = {nodes_json};
const linksData = {links_json};

// adjacency set for O(1) lookup
const adjSet = new Set();
for (const l of linksData) adjSet.add(l.source + ',' + l.target);
function connected(a, b) {{ return adjSet.has(a+','+b) || adjSet.has(b+','+a); }}

const selected = new Set();

// ── D3 setup ──────────────────────────────────────────────────────────
const canvas = document.getElementById('canvas');
const W = () => canvas.clientWidth;
const H = () => canvas.clientHeight;

const svg = d3.select('#canvas').append('svg');
const g   = svg.append('g');

// zoom & pan
svg.call(d3.zoom().scaleExtent([0.2, 5]).on('zoom', e => g.attr('transform', e.transform)));

svg.append('defs');

const simulation = d3.forceSimulation(nodesData)
  .force('link',   d3.forceLink(linksData).id(d => d.id).distance(70))
  .force('charge', d3.forceManyBody().strength(-260))
  .force('center', d3.forceCenter(W() / 2, H() / 2))
  .force('collide', d3.forceCollide(28));

const link = g.append('g').selectAll('line')
  .data(linksData).join('line').attr('class', 'link');

const node = g.append('g').selectAll('g.node')
  .data(nodesData).join('g')
  .attr('class', 'node')
  .call(d3.drag()
    .on('start', (e, d) => {{ if (!e.active) simulation.alphaTarget(0.3).restart(); d.fx = d.x; d.fy = d.y; }})
    .on('drag',  (e, d) => {{ d.fx = e.x; d.fy = e.y; }})
    .on('end',   (e, d) => {{ if (!e.active) simulation.alphaTarget(0); d.fx = null; d.fy = null; }}));

node.append('circle')
  .attr('r', 18)
  .attr('fill', '#6366f1')
  .attr('stroke', '#818cf8');

node.append('text').attr('y', -4).text(d => `v${{d.id}}`);
node.append('text').attr('class', 'label-sub').attr('y', 7)
  .text(d => `p=${{d.profit}}`);

simulation.on('tick', () => {{
  link.attr('x1', d => d.source.x).attr('y1', d => d.source.y)
      .attr('x2', d => d.target.x).attr('y2', d => d.target.y);
  node.attr('transform', d => `translate(${{d.x}},${{d.y}})`);
}});

// ── tooltip ───────────────────────────────────────────────────────────
const tooltip = document.getElementById('tooltip');
node.on('mousemove', (e, d) => {{
  tooltip.style.opacity = 1;
  tooltip.style.left = (e.offsetX + 14) + 'px';
  tooltip.style.top  = (e.offsetY - 10) + 'px';
  tooltip.innerHTML =
    `<b>Vertex ${{d.id}}</b><br>` +
    `Profit: <b>${{d.profit}}</b><br>` +
    `Cost:   <b>${{d.cost}}</b>`;
}}).on('mouseleave', () => {{ tooltip.style.opacity = 0; }});

// ── click to select ───────────────────────────────────────────────────
node.on('click', (e, d) => {{
  e.stopPropagation();
  if (selected.has(d.id)) selected.delete(d.id);
  else selected.add(d.id);
  syncInputFromSelection();
  update();
}});

document.getElementById('clear-btn').addEventListener('click', () => {{
  selected.clear();
  document.getElementById('vertex-input').value = '';
  document.getElementById('input-error-msg').textContent = '';
  document.getElementById('vertex-input').classList.remove('input-error');
  update();
}});

// ── vertex input box ──────────────────────────────────────────────────
const vertexInput  = document.getElementById('vertex-input');
const vertexGoBtn  = document.getElementById('vertex-input-go');
const errorMsg     = document.getElementById('input-error-msg');

function applyInputSelection() {{
  const raw = vertexInput.value.trim();
  errorMsg.textContent = '';
  vertexInput.classList.remove('input-error');

  if (raw === '') {{
    selected.clear();
    update();
    return;
  }}

  const parts = raw.split(/[\s,]+/).filter(Boolean);
  const ids = [];
  const bad = [];

  for (const p of parts) {{
    const n = parseInt(p, 10);
    if (isNaN(n) || n < 0 || n >= N) {{
      bad.push(p);
    }} else {{
      ids.push(n);
    }}
  }}

  if (bad.length > 0) {{
    errorMsg.textContent = `Unknown id(s): ${{bad.join(', ')}}`;
    vertexInput.classList.add('input-error');
    return;
  }}

  selected.clear();
  for (const id of ids) selected.add(id);
  update();
}}

function syncInputFromSelection() {{
  const sel = [...selected].sort((a, b) => a - b);
  vertexInput.value = sel.join(' ');
  errorMsg.textContent = '';
  vertexInput.classList.remove('input-error');
}}

vertexGoBtn.addEventListener('click', applyInputSelection);
vertexInput.addEventListener('keydown', e => {{
  if (e.key === 'Enter') applyInputSelection();
}});

// live update as user types (debounced 300 ms)
let debounceTimer;
vertexInput.addEventListener('input', () => {{
  clearTimeout(debounceTimer);
  debounceTimer = setTimeout(applyInputSelection, 300);
}});

// ── update visuals + panel ────────────────────────────────────────────
function update() {{
  const sel = [...selected];
  const n   = sel.length;

  // check clique: every pair must be connected
  let isClique = true;
  for (let i = 0; i < sel.length && isClique; i++)
    for (let j = i+1; j < sel.length && isClique; j++)
      if (!connected(sel[i], sel[j])) isClique = false;

  const totalProfit = sel.reduce((s, v) => s + nodesData[v].profit, 0);
  const totalCost   = sel.reduce((s, v) => s + nodesData[v].cost,   0);
  const withinBudget = totalCost <= B;
  const validClique  = isClique && withinBudget;

  // ── node colours ──────────────────────────────────────────────────
  node.select('circle')
    .attr('r', d => selected.has(d.id) ? 22 : 18)
    .attr('fill', d => {{
      if (!selected.has(d.id)) return '#6366f1';
      if (n === 1)             return '#f59e0b';
      if (validClique)         return '#4ade80';
      if (!isClique)           return '#f87171';
      return '#f59e0b';
    }})
    .attr('stroke', d => {{
      if (!selected.has(d.id)) return '#818cf8';
      if (n === 1)             return '#d97706';
      if (validClique)         return '#16a34a';
      if (!isClique)           return '#dc2626';
      return '#d97706';
    }});

  // ── edge colours ──────────────────────────────────────────────────
  link.attr('class', d => {{
    const su = selected.has(d.source.id ?? d.source);
    const sv = selected.has(d.target.id ?? d.target);
    if (su && sv) return validClique ? 'link clique-edge' : 'link highlighted';
    if (su || sv) return 'link highlighted';
    return 'link';
  }});

  // ── sidebar panel ────────────────────────────────────────────────
  const listEl   = document.getElementById('selected-list');
  const statusEl = document.getElementById('status-box');
  const titleEl  = statusEl.querySelector('.status-title');
  const bodyEl   = document.getElementById('status-body');

  if (n === 0) {{
    listEl.innerHTML = '<span style="color:#475569;font-style:italic">none</span>';
    statusEl.className = '';
    titleEl.textContent = 'No selection';
    bodyEl.innerHTML = '<span style="color:#64748b">Click nodes or type IDs above.</span>';
    return;
  }}

  listEl.innerHTML = sel.sort((a,b)=>a-b)
    .map(v => `<span>v${{v}} (p=${{nodesData[v].profit}}, c=${{nodesData[v].cost}})</span>`)
    .join('');

  // missing edges report
  const missingEdges = [];
  for (let i = 0; i < sel.length; i++)
    for (let j = i+1; j < sel.length; j++)
      if (!connected(sel[i], sel[j]))
        missingEdges.push(`v${{sel[i]}}–v${{sel[j]}}`);

  let cls, title, body;
  if (n === 1) {{
    cls   = '';
    title = `Vertex ${{sel[0]}} selected`;
    body  = `Profit: <b>${{totalProfit}}</b> &nbsp;|&nbsp; Cost: <b>${{totalCost}}</b> / ${{B}}`;
  }} else if (!isClique) {{
    cls   = 'invalid';
    title = 'Not a clique';
    body  = `Missing edges: ${{missingEdges.join(', ')}}<br>`
          + `Profit: <b>${{totalProfit}}</b> &nbsp;|&nbsp; Cost: <b>${{totalCost}}</b> / ${{B}}`;
  }} else if (!withinBudget) {{
    cls   = 'over';
    title = 'Valid clique — over budget';
    body  = `Cost <b>${{totalCost}}</b> exceeds B = ${{B}} (over by ${{totalCost - B}})<br>`
          + `Profit: <b>${{totalProfit}}</b>`;
  }} else {{
    cls   = 'valid';
    title = 'Valid clique ✓';
    body  = `Profit: <b>${{totalProfit}}</b> &nbsp;|&nbsp; Cost: <b>${{totalCost}}</b> / ${{B}}`;
  }}

  statusEl.className = cls;
  titleEl.textContent = title;
  bodyEl.innerHTML = body;
}}

update();

// re-center force on resize
window.addEventListener('resize', () => {{
  simulation.force('center', d3.forceCenter(W()/2, H()/2));
  simulation.alpha(0.1).restart();
}});
</script>
</body>
</html>"""

def main():
    parser = argparse.ArgumentParser(description="Visualize a clique problem graph as interactive HTML")
    parser.add_argument("input",       help="Input graph file")
    parser.add_argument("--out",       default=None, help="Output HTML file (default: <input>.html)")
    parser.add_argument("--open",      action="store_true", help="Auto-open in browser after generating")
    args = parser.parse_args()

    if not os.path.exists(args.input):
        print(f"Error: file not found: {args.input}")
        sys.exit(1)

    N, E, B, profit, cost, edges = parse_input(args.input)
    out_path = args.out or (os.path.splitext(args.input)[0] + ".html")
    html = build_html(N, E, B, profit, cost, edges, os.path.basename(args.input))

    with open(out_path, "w") as f:
        f.write(html)

    print(f"Generated: {out_path}  (N={N}, E={E}, B={B})")

    if args.open:
        webbrowser.open("file://" + os.path.abspath(out_path))

if __name__ == "__main__":
    main()