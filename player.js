"use strict";

const canvas = document.querySelector("canvas");
const seek = document.querySelector("#seek");
const toggle = document.querySelector("#toggle");
const replay = document.querySelector("#replay");
const full = document.querySelector("#full");
const phase = document.querySelector("#phase");
const clock = document.querySelector("output");
const error = document.querySelector("#error");
const artwork = new Image();
seek.max = durationMs;
full.hidden = !document.fullscreenEnabled;
for (const el of [seek, toggle, replay]) el.disabled = true;

function setup() {
  const render = createRenderer(canvas, artwork);
  let ms = 0, origin = 0, request = null;
  for (const el of [seek, toggle, replay]) el.disabled = false;

  function show(time) {
    ms = Math.max(0, Math.min(durationMs, time));
    render(ms);
    seek.value = Math.round(ms);
    clock.value = (ms/1000).toFixed(2) + " / " + (durationMs/1000).toFixed(2) + " s";
    phase.textContent = ms < inventoryMs ? "01 / 自检" : ms < durationMs ? "02 / 启动" : "03 / 就绪";
  }
  function pause() {
    if (request !== null) cancelAnimationFrame(request);
    request = null;
    toggle.textContent = "播放";
  }
  function tick(now) {
    show(now-origin);
    if (ms === durationMs) pause();
    else request = requestAnimationFrame(tick);
  }
  function play(from = ms) {
    pause();
    show(from >= durationMs ? 0 : from);
    origin = performance.now()-ms;
    toggle.textContent = "暂停";
    request = requestAnimationFrame(tick);
  }
  function switchPlayback() {
    if (request === null) play();
    else pause();
  }
  function scrub(to) {
    pause();
    show(to);
  }
  toggle.onclick = canvas.onclick = switchPlayback;
  replay.onclick = () => play(0);
  seek.oninput = () => scrub(Number(seek.value));
  full.onclick = async () => {
    try {
      if (document.fullscreenElement) await document.exitFullscreen();
      else await canvas.requestFullscreen();
    } catch {
      error.hidden = false;
      error.textContent = "当前浏览器无法进入全屏，可以继续在窗口中播放。";
    }
  };
  document.addEventListener("keydown", event => {
    if (event.altKey || event.ctrlKey || event.metaKey) return;
    if (event.code === "Space") {
      if (event.repeat) return;
      switchPlayback();
    } else if (event.key === "ArrowLeft" || event.key === "ArrowRight") {
      scrub(ms + (event.key === "ArrowLeft" ? -1 : 1)*1000/60);
    } else if (event.code === "KeyF" && !full.hidden) full.click();
    else if (event.code === "KeyR") play(0);
    else return;
    event.preventDefault();
  });
  document.addEventListener("visibilitychange", () => {
    if (document.hidden) pause();
  });
  if (matchMedia("(prefers-reduced-motion: reduce)").matches) show(durationMs);
  else play(0);
}

artwork.onload = setup;
artwork.onerror = () => {
  error.hidden = false;
  error.textContent = "找不到 assets/frame-150.png。请解压整个项目后再打开 index.html。";
};
artwork.src = "assets/frame-150.png";
