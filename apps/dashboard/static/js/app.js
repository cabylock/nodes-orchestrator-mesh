/** Main application – mesh/node rendering, commands, polling, init. */

import { fetchMeshes, sendCommand } from './api.js';
import { openChartModal, closeChartModal } from './chart.js';

window.sendCmd = handleSendCmd;
window.toggleMesh = toggleMesh;
window.openChart = handleOpenChart;
window.closeChartModal = closeChartModal;

const meshes = {};
const POLL_INTERVAL_MS = 5000;

// ── Logging ──────────────────────────────────────────────────

function log(msg) {
    const el = document.getElementById('logBox');
    const t = new Date().toLocaleTimeString();
    el.innerHTML += `<div class="log-entry"><span class="time">${t}</span>${msg}</div>`;
    el.scrollTop = el.scrollHeight;
}

function ensureMesh(meshId) {
    if (!meshes[meshId]) meshes[meshId] = { hub_online: false, nodes: {} };
    return meshes[meshId];
}

// ── Polling ──────────────────────────────────────────────────

async function pollMeshes() {
    try {
        const list = await fetchMeshes();
        for (const m of list) {
            const mesh = ensureMesh(m.mesh_id);
            mesh.hub_online = m.hub_online;
            for (const n of m.nodes) {
                mesh.nodes[n.node_id] = { ...n, online: true };
            }
        }
        render();
    } catch (_) {}
}

// ── Render ───────────────────────────────────────────────────

function render() {
    const list = document.getElementById('meshList');
    const empty = document.getElementById('emptyState');
    const meshIds = Object.keys(meshes);

    if (meshIds.length === 0) { empty.style.display = ''; return; }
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
                        <div class="modules-list">${renderModules(meshId, n)}</div>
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
                <button class="btn btn-chart" onclick="openChart('${meshId}','${node.node_id}','${m.name}')">Chart</button>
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

async function handleSendCmd(meshId, nodeId, command, moduleName) {
    try {
        const data = await sendCommand(meshId, nodeId, command, moduleName);
        log(`Sent <b>${command}</b> to ${meshId}/${nodeId}/${moduleName}: ${data.status}`);
    } catch (e) {
        log(`Failed to send command: ${e.message}`);
    }
}

function handleOpenChart(meshId, nodeId, measurement) {
    const mesh = meshes[meshId];
    const node = mesh?.nodes[nodeId];
    const modules = node?.modules || [];
    openChartModal(meshId, nodeId, measurement, modules);
}

// ── Init ─────────────────────────────────────────────────────

pollMeshes();
setInterval(pollMeshes, POLL_INTERVAL_MS);
