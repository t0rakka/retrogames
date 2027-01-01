const canvas = document.querySelector('canvas'), panel = document.querySelector('main');
const message = document.querySelector('#message'), button = document.querySelector('button');
const bar = document.querySelector('progress');
const params = new URLSearchParams(location.search);
const started = performance.now();
let playing = false, startedOnce = false, failed = false;
function action(label, callback) {
    button.textContent = label;
    button.onclick = callback;
    button.hidden = false;
}
function progress(text) {
    if (failed) return;
    button.hidden = bar.hidden = true;
    panel.hidden = false;
    message.textContent = text;
}
function failure(text) {
    if (failed) return;
    progress(text);
    failed = true;
    action('Retry', () => location.reload());
}
function ready(resume) {
    if (failed) return;
    if (resume) {
        panel.hidden = true;
        return;
    }
    playing = false;
    progress(startedOnce ? 'Game suspended' : 'Ready to play');
    if (!startedOnce) console.info('Ready in', Math.round(performance.now()-started), 'ms');
    action(startedOnce ? 'Resume' : 'Play', () => {
        panel.hidden = true;
        canvas.focus();
        Module._play();
        playing = startedOnce = true;
        Module.enterGame?.();
    });
    button.focus();
}
function suspend() {
    if (playing) canvas.blur();
}
window.addEventListener('blur', suspend);
document.addEventListener('visibilitychange', () => { if (document.hidden) suspend(); });
window.addEventListener('error', event => failure(event.message || 'Engine failed to load.'));
window.addEventListener('unhandledrejection', event => failure(String(event.reason)));

async function download(archive, launch) {
    if (!navigator.gpu) return failure('WebGPU requires a supported browser and HTTPS or localhost.');
    const controller = new AbortController();
    progress('Downloading '+archive+'…');
    action('Cancel', () => controller.abort());
    let ptr = 0;
    try {
        const response = await fetch(archive, {signal: controller.signal});
        if (!response.ok) throw Error('Archive download failed (HTTP ' + response.status + ')');
        const total = Number(response.headers.get('Content-Length'));
        let size = 0;
        if (total && !response.headers.get('Content-Encoding')) {
            ptr = Module._malloc(total);
            if (!ptr) throw Error('Insufficient memory for the archive.');
            bar.hidden = false;
            bar.max = total;
            const reader = response.body.getReader();
            for (;;) {
                const {value, done} = await reader.read();
                if (done) break;
                if (size+value.length>total) throw Error('Invalid archive size.');
                Module.HEAPU8.set(value, ptr+size);
                size += value.length;
                bar.value = size;
                message.textContent = 'Downloading ' + Math.floor(size*100/total) + '%';
            }
            if (size!==total) throw Error('Incomplete archive.');
        } else {
            const bytes = new Uint8Array(await response.arrayBuffer());
            size = bytes.length;
            ptr = Module._malloc(size);
            if (!ptr) throw Error('Insufficient memory for the archive.');
            Module.HEAPU8.set(bytes, ptr);
        }
        console.info('Downloaded', size, 'bytes in', Math.round(performance.now()-started), 'ms since launch');
        progress('Mounting archive…');
        const data = ptr;
        ptr = 0; // launch takes ownership
        launch(data,size);
    } catch (error) {
        if (ptr) Module._free(ptr);
        failure(controller.signal.aborted ? 'Download cancelled.' : String(error));
    }
}
