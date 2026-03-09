/** Chart modal – renders historical data from InfluxDB via Chart.js. */

import { fetchHistory } from './api.js';

const TAG_FIELDS = new Set([
    'time', 'mesh_id', 'node_id', 'module_type', 'iox::column_type',
]);

const COLORS = [
    '#6c5ce7', '#00b894', '#fdcb6e', '#e17055',
    '#74b9ff', '#a29bfe', '#55efc4', '#fab1a0',
];

const TIME_RANGES = [
    { label: '15m', minutes: 15 },
    { label: '1h',  minutes: 60 },
    { label: '6h',  minutes: 360 },
    { label: '24h', minutes: 1440 },
];

let chartInstance = null;
let state = { meshId: null, nodeId: null, measurement: null, minutes: 60 };

// ── Public API ───────────────────────────────────────────────

/** Open the chart modal for a specific module of a node. */
export function openChartModal(meshId, nodeId, measurement, modules) {
    state = { meshId, nodeId, measurement, minutes: 60 };

    document.getElementById('chartNodeName').textContent = `${meshId} / ${nodeId}`;

    renderMeasurementTabs(modules, measurement);
    renderTimeRangeButtons(60);

    document.getElementById('chartModal').classList.add('open');
    loadChart();
}

export function closeChartModal() {
    document.getElementById('chartModal').classList.remove('open');
    destroyChart();
}

export function selectMeasurement(name) {
    state.measurement = name;
    document.querySelectorAll('.chart-tab').forEach(tab => {
        tab.classList.toggle('active', tab.dataset.name === name);
    });
    loadChart();
}

export function selectTimeRange(minutes) {
    state.minutes = minutes;
    document.querySelectorAll('.time-range-btn').forEach(btn => {
        btn.classList.toggle('active', Number(btn.dataset.minutes) === minutes);
    });
    loadChart();
}

// ── Internal ─────────────────────────────────────────────────

function renderMeasurementTabs(modules, activeName) {
    const el = document.getElementById('chartTabs');
    el.innerHTML = modules.map(m => {
        const active = m.name === activeName ? ' active' : '';
        return `<button class="chart-tab${active}" data-name="${m.name}">${m.name}</button>`;
    }).join('');

    el.onclick = (e) => {
        const btn = e.target.closest('.chart-tab');
        if (btn) selectMeasurement(btn.dataset.name);
    };
}

function renderTimeRangeButtons(activeMinutes) {
    const el = document.getElementById('chartTimeRange');
    el.innerHTML = TIME_RANGES.map(r => {
        const active = r.minutes === activeMinutes ? ' active' : '';
        return `<button class="time-range-btn${active}" data-minutes="${r.minutes}">${r.label}</button>`;
    }).join('');

    el.onclick = (e) => {
        const btn = e.target.closest('.time-range-btn');
        if (btn) selectTimeRange(Number(btn.dataset.minutes));
    };
}

async function loadChart() {
    const container = document.getElementById('chartContainer');
    const canvas = document.getElementById('chartCanvas');
    const errorEl = document.getElementById('chartError');
    const countEl = document.getElementById('chartCount');

    container.classList.add('loading');
    errorEl.style.display = 'none';
    canvas.style.display = 'none';
    countEl.textContent = '';

    try {
        const data = await fetchHistory(
            state.meshId, state.nodeId, state.measurement, state.minutes,
        );

        if (data.error) {
            showError(data.error);
            return;
        }

        const rows = data.rows || [];
        if (rows.length === 0) {
            showError('No data available for this time range');
            return;
        }

        countEl.textContent = `${rows.length} data points`;
        renderChart(rows, canvas);
        canvas.style.display = '';
    } catch (e) {
        showError(e.message);
    } finally {
        container.classList.remove('loading');
    }
}

function renderChart(rows, canvas) {
    destroyChart();

    const numericFields = Object.keys(rows[0]).filter(
        k => !TAG_FIELDS.has(k) && typeof rows[0][k] === 'number',
    );

    if (numericFields.length === 0) {
        showError('No numeric fields found in this measurement');
        return;
    }

    const labels = rows.map(r => new Date(r.time));

    const datasets = numericFields.map((field, i) => ({
        label: field,
        data: rows.map(r => r[field]),
        borderColor: COLORS[i % COLORS.length],
        backgroundColor: COLORS[i % COLORS.length] + '20',
        borderWidth: 2,
        pointRadius: rows.length > 100 ? 0 : 3,
        pointHoverRadius: 5,
        tension: 0.3,
        fill: true,
    }));

    chartInstance = new Chart(canvas, {
        type: 'line',
        data: { labels, datasets },
        options: {
            responsive: true,
            maintainAspectRatio: false,
            interaction: { mode: 'index', intersect: false },
            plugins: {
                legend: {
                    labels: { color: '#e4e6f0', usePointStyle: true, pointStyle: 'circle' },
                },
                tooltip: {
                    backgroundColor: '#1a1d27',
                    borderColor: '#2e3348',
                    borderWidth: 1,
                    titleColor: '#e4e6f0',
                    bodyColor: '#8b8fa3',
                    callbacks: {
                        title: (items) => {
                            const d = new Date(items[0].parsed.x);
                            return d.toLocaleString();
                        },
                    },
                },
            },
            scales: {
                x: {
                    type: 'time',
                    ticks: { color: '#8b8fa3', maxTicksLimit: 10 },
                    grid: { color: '#2e334840' },
                },
                y: {
                    ticks: { color: '#8b8fa3' },
                    grid: { color: '#2e334840' },
                },
            },
        },
    });
}

function destroyChart() {
    if (chartInstance) {
        chartInstance.destroy();
        chartInstance = null;
    }
}

function showError(message) {
    const canvas = document.getElementById('chartCanvas');
    const errorEl = document.getElementById('chartError');
    canvas.style.display = 'none';
    errorEl.style.display = '';
    errorEl.textContent = message;
}
