// mesh_id -> { hub_online, nodes: { node_id -> { node_id, mesh_id, online, modules } } }
const meshes = {};
let ws;

function log(msg) {
    const el = document.getElementById('logBox');
    const t = new Date().toLocaleTimeString();
    el.innerHTML += `<div class="log-entry"><span class="time">${t}</span>${msg}</div>`;
    el.scrollTop = el.scrollHeight;
}

function ensureMesh(meshId) {
    if (!meshes[meshId]) {
        meshes[meshId] = { hub_online: false, nodes: {} };
    }
    return meshes[meshId];
}

// ── WebSocket ────────────────────────────────────────────────

function connectWs() {
    const proto = location.protocol === 'https:' ? 'wss' : 'ws';
    ws = new WebSocket(`${proto}://${location.host}/ws`);

    ws.onopen = () => {
        document.getElementById('wsStatus').textContent = 'WS: Connected';
        document.getElementById('wsStatus').className = 'ws-indicator connected';
        log('WebSocket connected');
    };

    ws.onclose = () => {
        document.getElementById('wsStatus').textContent = 'WS: Disconnected';
        document.getElementById('wsStatus').className = 'ws-indicator disconnected';
        log('WebSocket disconnected, reconnecting in 3s...');
        setTimeout(connectWs, 3000);
    };

    ws.onmessage = (ev) => {
        handleMessage(JSON.parse(ev.data));
    };
}

function handleMessage(msg) {
    switch (msg.type) {
        case 'HubStatus': {
            const mesh = ensureMesh(msg.mesh_id);
            mesh.hub_online = msg.online;
            render();
            log(`Mesh <b>${msg.mesh_id}</b> hub is now ${msg.online ? 'online' : 'offline'}`);
            break;
        }
        case 'NodeData': {
            const mesh = ensureMesh(msg.mesh_id);
            mesh.nodes[msg.node_id] = {
                ...mesh.nodes[msg.node_id],
                ...msg,
                online: true,
            };
            render();
            log(`Mesh <b>${msg.mesh_id}</b> / Node <b>${msg.node_id}</b> data updated`);
            break;
        }
        case 'NodeStatus': {
            const mesh = ensureMesh(msg.mesh_id);
            if (mesh.nodes[msg.node_id]) {
                mesh.nodes[msg.node_id].online = msg.online;
            } else {
                mesh.nodes[msg.node_id] = {
                    node_id: msg.node_id,
                    mesh_id: msg.mesh_id,
                    online: msg.online,
                    modules: [],
                };
            }
            render();
            log(`Mesh <b>${msg.mesh_id}</b> / Node <b>${msg.node_id}</b> is now ${msg.online ? 'online' : 'offline'}`);
            break;
        }
    }
}

// ── Render ───────────────────────────────────────────────────

function render() {
    const list = document.getElementById('meshList');
    const empty = document.getElementById('emptyState');
    const meshIds = Object.keys(meshes);

    if (meshIds.length === 0) {
        empty.style.display = '';
        return;
    }
    empty.style.display = 'none';

    let html = '';
    for (const meshId of meshIds) {
        const mesh = meshes[meshId];
        const hubClass = mesh.hub_online ? 'online' : 'offline';
        const hubLabel = mesh.hub_online ? 'Hub Online' : 'Hub Offline';
        const nodeIds = Object.keys(mesh.nodes);

        html += `
        <div class="mesh-group">
            <div class="mesh-header" onclick="toggleMesh(this)">
                <span class="mesh-icon">▼</span>
                <span class="mesh-name">Mesh Network</span>
                <span class="mesh-id-label">${meshId}</span>
                <span class="mesh-hub-badge ${hubClass}">${hubLabel}</span>
            </div>
            <div class="tree-body">`;

        if (nodeIds.length === 0) {
            html += `<div class="tree-node"><div class="no-modules">No nodes reported yet</div></div>`;
        }

        for (const nodeId of nodeIds) {
            const n = mesh.nodes[nodeId];
            const online = n.online !== false;
            html += `
                <div class="tree-node">
                    <div class="node-card">
                        <div class="node-header">
                            <span class="node-name">${n.node_id}</span>
                            <span class="node-badge ${online ? 'online' : 'offline'}">${online ? 'Online' : 'Offline'}</span>
                        </div>
                        <div class="modules-list">
                            ${renderModules(meshId, n)}
                        </div>
                    </div>
                </div>`;
        }

        html += `</div></div>`;
    }

    list.innerHTML = html;
}

function renderModules(meshId, node) {
    if (!node.modules || node.modules.length === 0) {
        return '<div class="no-modules">No modules reported</div>';
    }
    return node.modules.map(m => `
        <div class="module-item">
            <div class="module-info">
                <span class="module-name">${m.name}</span>
                <span class="module-type">${m.module_type}</span>
            </div>
            <span class="module-state">${formatState(m.state)}</span>
            <div class="module-actions">
                <button class="btn" onclick="sendCmd('${meshId}','${node.node_id}','Toggle','${m.name}')">Toggle</button>
                <button class="btn" onclick="sendCmd('${meshId}','${node.node_id}','SetHigh','${m.name}')">High</button>
                <button class="btn" onclick="sendCmd('${meshId}','${node.node_id}','SetLow','${m.name}')">Low</button>
            </div>
        </div>
    `).join('');
}

function formatState(state) {
    if (state === null || state === undefined) return '—';
    if (typeof state === 'object') return JSON.stringify(state);
    return String(state);
}

function toggleMesh(headerEl) {
    headerEl.classList.toggle('collapsed');
    const body = headerEl.nextElementSibling;
    body.style.display = body.style.display === 'none' ? '' : 'none';
}

// ── Commands ─────────────────────────────────────────────────

async function sendCmd(meshId, nodeId, command, moduleName) {
    try {
        const res = await fetch(`/api/cmd/${meshId}/${nodeId}`, {
            method: 'POST',
            headers: { 'Content-Type': 'application/json' },
            body: JSON.stringify({ command, target_module: moduleName, params: null }),
        });
        const data = await res.json();
        log(`Sent <b>${command}</b> to ${meshId}/${nodeId}/${moduleName}: ${data.status}`);
    } catch (e) {
        log(`Failed to send command: ${e.message}`);
    }
}

// ── Init ─────────────────────────────────────────────────────

fetch('/api/meshes')
    .then(r => r.json())
    .then(list => {
        for (const m of list) {
            const mesh = ensureMesh(m.mesh_id);
            mesh.hub_online = m.hub_online;
            for (const n of m.nodes) {
                mesh.nodes[n.node_id] = { ...n, online: true };
            }
        }
        render();
    })
    .catch(() => {});

connectWs();
