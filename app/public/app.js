import './theme.js';
import { request } from './request.js';

const get = id => document.getElementById(id);
const sources = ['first', 'second'].map(get);
const form = get('compare');
const submit = get('submit');
const examples = get('examples');
const results = get('results');
const status = get('status');
const limit = 256 * 1024;
const modeButtons = [...form.querySelectorAll('button[data-mode]')];
function setMode(mode) {
    form.dataset.mode = mode;
    for (const button of modeButtons) button.setAttribute('aria-pressed', String(button.dataset.mode === mode));
}

for (const button of modeButtons) button.addEventListener('click', () => setMode(button.dataset.mode));

function showStatus(message, error = false) {
    status.textContent = message;
    status.toggleAttribute('data-error', error);
}

function setBusy(busy) {
    for (const control of form.elements) control.disabled = busy;
    examples.disabled = busy;
}

const importDialog = get('source-import');
const importForm = get('import-form');
const importStatus = get('import-status');
const urlFields = sources.map(source => get(`${source.id}-url`));
let importMode;
let activeImport;

for (const button of form.querySelectorAll('[data-import]')) {
    button.addEventListener('click', () => {
        importMode = button.dataset.import;
        importForm.reset();
        importStatus.textContent = '';
        importStatus.removeAttribute('data-error');
        get('import-title').textContent = importMode === 'github' ? 'Import GitHub files' : 'Import files from URLs';
        get('import-help').textContent = importMode === 'github'
            ? 'Paste two file links from public repositories. GitHub file pages and raw links work; a repository homepage is not a file.'
            : 'Paste two direct HTTPS links to source files. The host must allow browser access (CORS). Links that redirect are not supported.';
        importDialog.showModal();
    });
}

function sourceUrl(value, mode) {
    const url = new URL(value);
    if (url.protocol !== 'https:' || url.username || url.password) {
        throw new Error('Use an HTTPS file URL without embedded credentials.');
    }
    if (mode === 'url') return url;
    if (url.host === 'raw.githubusercontent.com' && /^\/[^/]+\/[^/]+\/[^/]+\/.+/.test(url.pathname)) return url;
    if (url.host === 'github.com') {
        const file = url.pathname.match(/^\/([\w-]+\/[\w.-]+)\/blob\/([^/]+\/.+)$/);
        if (file) return new URL(`https://raw.githubusercontent.com/${file[1]}/${file[2]}`);
    }
    throw new Error('Open a file in a public GitHub repository and copy its file link, or use its Raw URL.');
}

async function downloadSource(url, signal) {
    let response;
    try {
        response = await fetch(url, {
            mode: 'cors', credentials: 'omit', redirect: 'error', referrerPolicy: 'no-referrer',
            signal: AbortSignal.any([signal, AbortSignal.timeout(12_000)])
        });
    } catch (error) {
        if (signal.aborted) throw error;
        if (error.name === 'TimeoutError') throw new Error('The file download timed out. Try again.');
        throw new Error('Could not fetch the file. Check the link and use a direct download that allows browser access, or upload the file instead.');
    }
    const type = response.headers.get('content-type')?.split(';')[0].toLowerCase();
    const body = response.body;
    if (!response.ok || !body || type === 'text/html' || type === 'application/xhtml+xml') {
        await body?.cancel();
        if (!response.ok) throw new Error(`The host returned HTTP ${response.status}. Check that the file is public and the link is correct.`);
        throw new Error('This link did not return a source file. Use the raw file link, not a web page.');
    }
    const reader = body.getReader();
    const decoder = new TextDecoder();
    let bytes = 0;
    let text = '';
    try {
        while (true) {
            const { done, value } = await reader.read();
            if (done) break;
            bytes += value.byteLength;
            if (bytes > limit) throw new Error('Each source file must be 256 KiB or smaller.');
            text += decoder.decode(value, { stream: true });
        }
        text += decoder.decode();
        if (!text.trim() || text.includes('\0')) throw new Error('The link must return a non-empty text file.');
        if (new Blob([text]).size > limit) throw new Error('Each source file must be 256 KiB or smaller.');
        return text;
    } finally {
        reader.releaseLock();
    }
}

function cancelImport() {
    activeImport?.abort();
    importDialog.close();
}

get('import-cancel').addEventListener('click', cancelImport);
importDialog.addEventListener('cancel', event => {
    event.preventDefault();
    cancelImport();
});
importForm.addEventListener('submit', async event => {
    event.preventDefault();
    if (activeImport) return;
    const controller = new AbortController();
    activeImport = controller;
    for (const control of importForm.elements) if (control.id !== 'import-cancel') control.disabled = true;
    setBusy(true);
    importStatus.removeAttribute('data-error');
    importStatus.textContent = 'Loading source files...';
    try {
        const programs = ['A', 'B'];
        const urls = urlFields.map((field, i) => {
            try { return sourceUrl(field.value, importMode); }
            catch (error) { throw new Error(`Program ${programs[i]}: ${error.message}`); }
        });
        const loaded = await Promise.all(urls.map(async (url, i) => {
            try { return await downloadSource(url, controller.signal); }
            catch (error) { throw new Error(`Program ${programs[i]}: ${error.message}`); }
        }));
        for (const [i, source] of sources.entries()) {
            source.value = loaded[i];
            get(`${source.id}-file-status`).textContent = 'Imported source ready';
        }
        setMode('paste');
        results.hidden = true;
        showStatus('Both files loaded. Select Check Similarity to compare them.');
        importDialog.close();
    } catch (error) {
        if (!controller.signal.aborted) {
            importStatus.textContent = error.message;
            importStatus.setAttribute('data-error', '');
        }
    } finally {
        controller.abort();
        activeImport = undefined;
        for (const control of importForm.elements) control.disabled = false;
        setBusy(false);
        if (!importDialog.open) form.querySelector(`[data-import="${importMode}"]`).focus({ preventScroll: true });
    }
});

function renderTable(container, label, rows) {
    const table = document.createElement('table');
    const header = table.createTHead().insertRow();
    for (const title of [label, 'Program 1', 'Program 2']) {
        const cell = document.createElement('th');
        cell.scope = 'col';
        cell.textContent = title;
        header.append(cell);
    }
    const body = table.createTBody();
    for (const row of rows.slice(0, 500)) {
        const tr = body.insertRow();
        if (row[1] !== row[2]) tr.classList.add('different');
        for (const value of row) tr.insertCell().textContent = value;
    }
    container.replaceChildren(table);
    if (rows.length === 0 || rows.length > 500) {
        const note = document.createElement('p');
        note.textContent = rows.length === 0 ? 'None found.' : `Showing 500 of ${rows.length}; scores use all rows.`;
        container.append(note);
    }
}

for (const source of sources) {
    const picker = get(`${source.id}-file`);
    const zone = picker.closest('.upload');
    const fileStatus = get(`${picker.id}-status`);
    const prompt = fileStatus.textContent;
    source.addEventListener('input', () => {
        results.hidden = true;
        fileStatus.textContent = source.value.trim() ? 'Pasted code ready' : prompt;
    });
    async function loadFile(file) {
        setBusy(true);
        try {
            if (file.size > limit) throw new Error('Each source file must be 256 KiB or smaller.');
            source.value = await file.text();
            fileStatus.textContent = file.name;
            results.hidden = true;
            showStatus(`Loaded ${file.name}.`);
        } catch (error) {
            showStatus(error.message, true);
        } finally {
            picker.value = '';
            setBusy(false);
        }
    }
    picker.addEventListener('change', () => {
        const [file] = picker.files;
        if (file) void loadFile(file);
    });
    zone.addEventListener('dragover', event => {
        if (!event.dataTransfer.types.includes('Files')) return;
        event.preventDefault();
        if (!picker.disabled) zone.classList.add('dragging');
    });
    zone.addEventListener('dragleave', event => {
        if (!zone.contains(event.relatedTarget)) zone.classList.remove('dragging');
    });
    zone.addEventListener('drop', event => {
        event.preventDefault();
        zone.classList.remove('dragging');
        if (picker.disabled) return;
        const files = event.dataTransfer.files;
        if (files.length !== 1) {
            showStatus('Drop one source file at a time in each program panel.', true);
            return;
        }
        void loadFile(files[0]);
    });
}

examples.addEventListener('click', async () => {
    setBusy(true);
    try {
        const data = await request('/api/examples');
        for (const source of sources) {
            source.value = data[source.id];
            get(`${source.id}-file-status`).textContent = 'Example source ready';
        }
        setMode('paste');
        form.scrollIntoView();
        results.hidden = true;
        showStatus('Loaded the original and renamed selection sort programs.');
    } catch (error) {
        showStatus(error.message, true);
    } finally {
        setBusy(false);
    }
});

form.addEventListener('submit', async event => {
    event.preventDefault();
    results.hidden = true;
    const [first, second] = sources.map(source => source.value);
    if (!first.trim() || !second.trim()) {
        showStatus('Paste or load both programs before comparing.', true);
        return;
    }
    setBusy(true);
    showStatus('Comparing programs...');
    try {
        const report = await request('/api/compare', {
            method: 'POST',
            headers: { 'Content-Type': 'application/json' },
            body: JSON.stringify({ first, second })
        });
        get('keyword-distance').textContent = report.keywordDistance.toFixed(4);
        get('identifier-distance').textContent = report.identifierDistance.toFixed(4);
        get('combined-distance').textContent = report.combinedDistance.toFixed(4);
        get('verdict').textContent = report.verdict;
        get('vectors').textContent = [1, 2].map(i =>
            `X${i} = [${report.keywords.map(row => row[i]).join(', ')}]`
        ).join('\n');
        renderTable(get('keyword-table'), 'Keyword', report.keywords);
        renderTable(get('identifier-table'), 'Identifier', report.identifiers);
        results.hidden = false;
        showStatus('Comparison complete.');
        results.focus({ preventScroll: true });
        results.scrollIntoView();
    } catch (error) {
        showStatus(error.message, true);
    } finally {
        setBusy(false);
        if (results.hidden) submit.focus({ preventScroll: true });
    }
});
