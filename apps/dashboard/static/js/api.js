/** Centralized API layer – all HTTP calls go through here. */

export async function fetchMeshes() {
    const res = await fetch('/api/meshes');
    return res.json();
}

export async function sendCommand(meshId, nodeId, command, targetModule) {
    const res = await fetch(`/api/cmd/${meshId}/${nodeId}`, {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify({ command, target_module: targetModule, params: null }),
    });
    return res.json();
}

export async function fetchMeasurements() {
    const res = await fetch('/api/measurements');
    return res.json();
}

export async function fetchHistory(meshId, nodeId, measurement, minutes = 60) {
    const res = await fetch(
        `/api/history/${meshId}/${nodeId}/${encodeURIComponent(measurement)}?minutes=${minutes}`
    );
    return res.json();
}
