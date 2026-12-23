"use strict";

// All drawing coordinates use the original 1920 × 1200 layout grid.
// The artwork, including the lettering, comes from the project's last frame.
const inventoryMs = 2600;
const fadeGapMs = 150;
const titleMs = 2500;
const startMs = inventoryMs + fadeGapMs;
const durationMs = startMs + titleMs;

// Static sample output. The browser never queries hardware.
const inventory = [
  "TSC calibrated against UEFI Stall",
  "AMD Ryzen 7 8745HS",
  ..."SSE2 SSE4.2 AES-NI FMA AVX RDRAND POPCNT SSSE3 SSE4.1 AVX2 BMI1 BMI2 RDSEED SHA"
    .split(" ").map(name => "CPU feature      " + name),
  "Cache L1         32 KiB", "Cache L2         1024 KiB", "Cache L3         16384 KiB",
  ...[
    "Host bridge", "IOMMU", "PCI bridge", "PCI bridge", "PCI bridge", "PCI bridge",
    "SMBus", "ISA bridge", "NVMe", "Network", "USB controller", "USB controller",
    "Display", "HD audio", "Encryption controller", "USB controller", "HD audio",
    "PCI bridge", "PCI bridge", "USB controller", "USB controller", "HD audio",
    "Host bridge", "PCI bridge", "PCI bridge", "NVMe", "USB controller", "Display"
  ].map((device, i) => "PCI device       " + device.padEnd(25) + Math.floor(i/8).toString(16).padStart(2,"0")
    + ":" + (i % 8).toString().padStart(2,"0") + ".0"),
  "RAM read/write sample   1 MiB"
];

// Six timed brush strokes in the logo's own 464 × 156 coordinate system.
// Change a start/end pair to retime a stroke without editing the bitmap.
const strokes = [
  [250, 750, [[90,12],[40,12],[23,64],[43,51],[65,47],[85,51],[104,68],[110,96],[116,115],[131,134],[151,144],[178,142],[202,123]]],
  [450, 850, [[7,112],[21,132],[43,144],[68,144],[92,125]]],
  [410,1030, [[198,12],[146,12],[129,62],[150,50],[174,47],[194,54],[209,69],[221,107],[237,128],[259,140],[282,146],[306,140]]],
  [670,1120, [[359,45],[369,10],[411,139],[454,5]]],
  [180, 600, [[278,7],[254,12],[232,28],[217,54]]],
  [940,1460, [[278,7],[322,132],[340,114],[349,90],[348,65],[340,47],[323,31],[303,24]]]
];

function ramp(t, start, end) {
  const u = Math.min(1, Math.max(0, (t - start) / (end - start)));
  return u * u * (3 - 2 * u);
}

function brush(ctx, points, fraction) {
  if (fraction <= 0) return;
  const lengths = points.slice(1).map(([x,y], i) => Math.hypot(x-points[i][0], y-points[i][1]));
  let remaining = fraction * lengths.reduce((sum, length) => sum + length, 0);
  ctx.beginPath();
  ctx.moveTo(...points[0]);
  for (let i = 0; i < lengths.length && remaining > 0; i++) {
    const [x,y] = points[i], [nx,ny] = points[i+1];
    const k = Math.min(1, remaining / lengths[i]);
    ctx.lineTo(x + (nx-x)*k, y + (ny-y)*k);
    remaining -= lengths[i];
  }
  ctx.stroke();
}

function createRenderer(canvas, artwork) {
  const ctx = canvas.getContext("2d", {alpha: false});
  const scale = canvas.width / 1920;
  ctx.scale(scale, scale);
  const mask = document.createElement("canvas");
  mask.width = 928;
  mask.height = 312;
  const pen = mask.getContext("2d");
  pen.scale(2,2);
  pen.lineCap = pen.lineJoin = "round";
  pen.lineWidth = 25;

  // A crop of the plate is revealed by an animated alpha mask. No pixel
  // readback, external fonts, network calls or local HTTP server needed.
  function logo(t) {
    pen.clearRect(0,0,464,156);
    pen.save();
    const dot = ramp(t,0,160) * (1-ramp(t,220,360));
    pen.globalAlpha = dot;
    pen.beginPath();
    pen.arc(278,8,7,0,Math.PI*2);
    pen.fill();
    pen.globalAlpha = 1;
    for (const [a,b,points] of strokes) brush(pen, points, ramp(t,a,b));
    pen.globalAlpha = ramp(t,1430,1480);
    pen.fillRect(0,0,464,156);
    pen.globalAlpha = 1;
    pen.globalCompositeOperation = "source-in";
    pen.drawImage(artwork,728*scale,391*scale,464*scale,156*scale,0,0,464,156);
    pen.restore();
    ctx.drawImage(mask,728,391,464,156);
  }

  function reveal(x, y, w, h, alpha) {
    if (alpha <= 0 || w <= 0) return;
    ctx.globalAlpha = alpha;
    ctx.drawImage(artwork,x*scale,y*scale,w*scale,h*scale,x,y,w,h);
    ctx.globalAlpha = 1;
  }

  function title(t) {
    if (t >= 2420) {
      ctx.drawImage(artwork, 0, 0, 1920, 1200);
      return;
    }
    if (t < 1480) logo(t);
    else reveal(720,385,480,172,1);
    const head = ramp(t,1280,1700);
    reveal(860,300,200,68,head);
    reveal(500,429,205,80,head);
    reveal(1215,429,205,80,head);
    const half = 235 * ramp(t,1370,1880);
    reveal(960-half,565,2*half,20,1);
    reveal(700,590,520,65,ramp(t,1480,1900));
    reveal(660,655,600,52,ramp(t,1670,2090));
    reveal(0,830,1920,370,ramp(t,1680,2420));
    reveal(0,0,1920,150,ramp(t,1970,2420));
  }

  function diagnostics(ms) {
    const n = Math.min(inventory.length, 1 + Math.floor(ms * inventory.length / (inventoryMs*0.86)));
    const first = Math.max(0,n-28);
    ctx.font = '30px Consolas, "Liberation Mono", monospace';
    for (let i = first; i < n; i++) {
      const y = 61 + (i-first)*40;
      ctx.fillStyle = "#d4d9dd";
      ctx.fillText("[    ]",38,y);
      ctx.fillStyle = "#4be275";
      ctx.fillText("OK",74,y);
      ctx.fillStyle = "#e1e5e8";
      ctx.fillText(inventory[i],174,y);
    }
  }

  // Stateless rendering lets the seek bar move in both directions.
  return function render(ms) {
    ctx.fillStyle = "#000";
    ctx.fillRect(0,0,1920,1200);
    if (ms < inventoryMs) diagnostics(ms);
    else if (ms >= startMs) title(ms-startMs);
  };
}
