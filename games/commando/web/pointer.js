const captureChoice = document.querySelector('#capture');
const fullscreenChoice = document.querySelector('#fullscreen');
const hint = document.querySelector('#pointer-hint');
let hintTimer;
function notifyPlayer(text) {
    clearTimeout(hintTimer);
    hint.textContent = text;
    hint.hidden = false;
    hintTimer = setTimeout(() => { hint.hidden = true; }, 2800);
}
function pointerStatus(locked, denied) {
    hint.hidden = true;
    if (locked) notifyPlayer('Esc pauses and releases the mouse');
    if (denied) {
        captureChoice.checked = false;
        notifyPlayer('Mouse capture unavailable. Playing with a free cursor.');
    }
}
function exitGame() {
    startedOnce = false;
    suspend();
    if (document.fullscreenElement) document.exitFullscreen().catch(() => {});
}
// A paused game keeps its own menu visible across a tab switch.
window.addEventListener('focus', () => {
    if (playing && document.activeElement === document.body) canvas.focus();
});
if (!document.fullscreenEnabled) fullscreenChoice.disabled = true;
function enterGame() {
    // Resume requests pointer lock first, while activation is still available.
    if (fullscreenChoice.checked && !document.fullscreenElement) {
        document.documentElement.requestFullscreen().catch(() => {
            fullscreenChoice.checked = false;
            notifyPlayer('Fullscreen unavailable. Playing in a window.');
        });
    }
}
