(() => {
  const canvas = document.getElementById("game");
  const ctx = canvas.getContext("2d");

  const IN_UP = 1, IN_DOWN = 2, IN_LEFT = 4, IN_RIGHT = 8;
  const IN_DASH = 16, IN_ECHO = 32, IN_REWIND = 64;

  const keys = new Set();
  let state = null;
  let busy = false;
  let rewindHold = false;
  let pendingEcho = false;

  const sectorBtns = document.getElementById("sector-btns");
  for (let i = 0; i < 5; i++) {
    const b = document.createElement("button");
    b.className = "btn small";
    b.textContent = String(i + 1);
    b.onclick = () => loadLevel(i);
    sectorBtns.appendChild(b);
  }

  window.addEventListener("keydown", (e) => {
    const k = e.key.toLowerCase();
    if (["arrowup","arrowdown","arrowleft","arrowright"," "].includes(k)) e.preventDefault();
    keys.add(k);
    if (k === "e") pendingEcho = true;
    if (k >= "1" && k <= "5") loadLevel(Number(k) - 1);
  });
  window.addEventListener("keyup", (e) => keys.delete(e.key.toLowerCase()));

  document.getElementById("btn-echo").onclick = () => { pendingEcho = true; };
  const btnRewind = document.getElementById("btn-rewind");
  btnRewind.onmousedown = () => { rewindHold = true; };
  btnRewind.onmouseup = btnRewind.onmouseleave = () => { rewindHold = false; };
  document.getElementById("btn-reset").onclick = resetLevel;
  document.getElementById("btn-retry").onclick = resetLevel;
  document.getElementById("btn-next").onclick = () => loadLevel(((state?.level ?? 0) + 1) % 5);

  function inputMask() {
    let m = 0;
    if (keys.has("w") || keys.has("arrowup")) m |= IN_UP;
    if (keys.has("s") || keys.has("arrowdown")) m |= IN_DOWN;
    if (keys.has("a") || keys.has("arrowleft")) m |= IN_LEFT;
    if (keys.has("d") || keys.has("arrowright")) m |= IN_RIGHT;
    if (keys.has(" ")) m |= IN_DASH;
    if (keys.has("r") || rewindHold) m |= IN_REWIND;
    if (pendingEcho) { m |= IN_ECHO; pendingEcho = false; }
    return m;
  }

  async function api(url) {
    const res = await fetch(url);
    return res.json();
  }

  async function loadLevel(id) {
    state = await api(`/api/level?id=${id}`);
    render();
  }

  async function resetLevel() {
    state = await api("/api/reset");
    render();
  }

  function updateHUD(s) {
    document.getElementById("hud-level").textContent = String(s.level + 1).padStart(2, "0");
    document.getElementById("hud-score").textContent = String(s.score);
    document.getElementById("hud-time").textContent = s.time.toFixed(1) + "s";
    document.getElementById("hud-cores").textContent = String(s.coresRemaining);
    document.getElementById("hud-echoes").textContent = String(s.echoes.length);
    document.getElementById("hud-hint").textContent = s.hint;

    const hpEl = document.getElementById("hud-hp");
    hpEl.innerHTML = "";
    for (let i = 0; i < s.player.maxHp; i++) {
      const pip = document.createElement("div");
      pip.className = "hp-pip" + (i < s.player.hp ? " on" : "");
      hpEl.appendChild(pip);
    }

    const pct = Math.min(100, (s.histCount / s.histCap) * 100);
    document.getElementById("tl-fill").style.width = pct.toFixed(1) + "%";
    document.getElementById("tl-count").textContent = `${s.histCount}/${s.histCap}`;

    Array.from(sectorBtns.children).forEach((b, i) => {
      b.classList.toggle("active", i === s.level);
    });

    const ov = document.getElementById("overlay");
    if (s.mode === 2) {
      ov.classList.remove("hidden");
      document.getElementById("ov-title").textContent = "SECTOR CLEARED";
      document.getElementById("ov-sub").textContent = `Score: ${s.score} • Time: ${s.time.toFixed(1)}s (Par ${s.par.toFixed(0)}s)`;
    } else if (s.mode === 3) {
      ov.classList.remove("hidden");
      document.getElementById("ov-title").textContent = "INTEGRITY LOST";
      document.getElementById("ov-sub").textContent = "Rewind or retry the sector.";
    } else {
      ov.classList.add("hidden");
    }
  }

  function render() {
    if (!state) return;
    const s = state;
    const ts = s.tileSize;
    updateHUD(s);

    ctx.save();
    ctx.fillStyle = "#0a0f1e";
    ctx.fillRect(0, 0, canvas.width, canvas.height);

    if (s.shake > 0.2) {
      ctx.translate((Math.random() - 0.5) * s.shake * 2, (Math.random() - 0.5) * s.shake * 2);
    }

    // Subtle grid
    ctx.strokeStyle = "rgba(51, 65, 85, 0.35)";
    ctx.lineWidth = 1;
    for (let x = 0; x <= s.mapW; x++) {
      ctx.beginPath(); ctx.moveTo(x * ts, 0); ctx.lineTo(x * ts, s.mapH * ts); ctx.stroke();
    }
    for (let y = 0; y <= s.mapH; y++) {
      ctx.beginPath(); ctx.moveTo(0, y * ts); ctx.lineTo(s.mapW * ts, y * ts); ctx.stroke();
    }

    // Tiles
    for (let y = 0; y < s.mapH; y++) {
      for (let x = 0; x < s.mapW; x++) {
        const t = s.tiles[y][x];
        const px = x * ts, py = y * ts;
        if (t === 1) {
          ctx.fillStyle = "#1e293b";
          ctx.fillRect(px, py, ts, ts);
          ctx.fillStyle = "#334155";
          ctx.fillRect(px + 2, py + 2, ts - 4, ts - 4);
        } else if (t === 2) {
          ctx.fillStyle = "#334155";
          ctx.fillRect(px + 4, py + 4, ts - 8, ts - 8);
          ctx.strokeStyle = "rgba(148, 163, 184, 0.45)";
          ctx.strokeRect(px + 6, py + 6, ts - 12, ts - 12);
        } else if (t === 3) {
          ctx.fillStyle = "rgba(185, 28, 28, 0.45)";
          ctx.fillRect(px + 2, py + 2, ts - 4, ts - 4);
          ctx.strokeStyle = "rgba(248, 113, 113, 0.7)";
          ctx.strokeRect(px + 5, py + 5, ts - 10, ts - 10);
        } else if (t === 4) {
          const cx = px + ts / 2, cy = py + ts / 2;
          ctx.beginPath();
          ctx.arc(cx, cy, ts * 0.36, 0, Math.PI * 2);
          ctx.fillStyle = s.exitUnlocked ? "rgba(52, 211, 153, 0.85)" : "rgba(100, 116, 139, 0.45)";
          ctx.fill();
          if (s.exitUnlocked) {
            ctx.beginPath();
            ctx.arc(cx, cy, ts * 0.52, 0, Math.PI * 2);
            ctx.strokeStyle = "rgba(52, 211, 153, 0.45)";
            ctx.lineWidth = 3;
            ctx.stroke();
          }
        }
      }
    }

    // Plates
    for (const pl of s.plates) {
      ctx.beginPath();
      ctx.arc(pl.x, pl.y, pl.r, 0, Math.PI * 2);
      ctx.fillStyle = pl.pressed ? "rgba(56, 189, 248, 0.85)" : "rgba(245, 158, 11, 0.25)";
      ctx.fill();
      ctx.lineWidth = 2;
      ctx.strokeStyle = pl.pressed ? "#38bdf8" : "#f59e0b";
      ctx.stroke();
    }

    // Gates
    for (const gt of s.gates) {
      const px = gt.tx * ts, py = gt.ty * ts, gw = gt.w * ts, gh = gt.h * ts;
      if (!gt.open) {
        ctx.fillStyle = "rgba(244, 63, 94, 0.65)";
        ctx.fillRect(px + 8, py, gw - 16, gh);
        ctx.fillStyle = "#fda4af";
        ctx.fillRect(px + 18, py, gw - 36, gh);
      } else {
        ctx.fillStyle = "rgba(52, 211, 153, 0.55)";
        ctx.fillRect(px + 6, py, gw - 12, 6);
        ctx.fillRect(px + 6, py + gh - 6, gw - 12, 6);
      }
    }

    // Cores
    for (const c of s.cores) {
      if (c.collected) continue;
      const bob = Math.sin(c.phase) * 3;
      ctx.beginPath();
      ctx.arc(c.x, c.y + bob, 16, 0, Math.PI * 2);
      ctx.fillStyle = "rgba(251, 191, 36, 0.22)";
      ctx.fill();
      ctx.beginPath();
      ctx.arc(c.x, c.y + bob, 8, 0, Math.PI * 2);
      ctx.fillStyle = "#fde047";
      ctx.fill();
    }

    // Enemies
    for (const en of s.enemies) {
      if (en.kind === 1) {
        ctx.strokeStyle = "rgba(244, 63, 94, 0.35)";
        ctx.lineWidth = 8;
        ctx.beginPath(); ctx.moveTo(en.x, en.y); ctx.lineTo(en.bx, en.by); ctx.stroke();
        ctx.strokeStyle = "#fb7185";
        ctx.lineWidth = 2.5;
        ctx.beginPath(); ctx.moveTo(en.x, en.y); ctx.lineTo(en.bx, en.by); ctx.stroke();
        ctx.fillStyle = "#be123c";
        ctx.beginPath(); ctx.arc(en.x, en.y, en.r, 0, Math.PI * 2); ctx.fill();
        ctx.fillStyle = "#fecdd3";
        ctx.beginPath(); ctx.arc(en.x, en.y, en.r * 0.42, 0, Math.PI * 2); ctx.fill();
      } else if (en.kind === 0) {
        ctx.fillStyle = "#ef4444";
        ctx.beginPath(); ctx.arc(en.x, en.y, en.r, 0, Math.PI * 2); ctx.fill();
      } else {
        ctx.fillStyle = "#c084fc";
        ctx.beginPath(); ctx.arc(en.x, en.y, en.r, 0, Math.PI * 2); ctx.fill();
      }
    }

    // Echoes
    for (const ec of s.echoes) {
      ctx.beginPath();
      ctx.arc(ec.x, ec.y, 20, 0, Math.PI * 2);
      ctx.fillStyle = "rgba(56, 189, 248, 0.2)";
      ctx.fill();
      ctx.beginPath();
      ctx.arc(ec.x, ec.y, 13, 0, Math.PI * 2);
      ctx.fillStyle = "rgba(125, 211, 252, 0.85)";
      ctx.fill();
      ctx.strokeStyle = "#e0f2fe";
      ctx.lineWidth = 2;
      ctx.stroke();
    }

    // Player
    const p = s.player;
    ctx.beginPath();
    ctx.arc(p.x, p.y, 22, 0, Math.PI * 2);
    ctx.fillStyle = "rgba(34, 211, 238, 0.24)";
    ctx.fill();
    ctx.beginPath();
    ctx.arc(p.x, p.y, 14, 0, Math.PI * 2);
    ctx.fillStyle = p.invuln > 0 && Math.floor(s.tick / 4) % 2 === 0 ? "#ffffff" : "#22d3ee";
    ctx.fill();
    ctx.beginPath();
    ctx.arc(p.x + Math.cos(p.facing) * 6, p.y + Math.sin(p.facing) * 6, 4, 0, Math.PI * 2);
    ctx.fillStyle = "#ffffff";
    ctx.fill();

    // Particles
    for (const pt of s.particles) {
      const a = Math.max(0, pt.life / pt.max);
      const r = (pt.c >> 16) & 255, g = (pt.c >> 8) & 255, b = pt.c & 255;
      ctx.fillStyle = `rgba(${r},${g},${b},${a.toFixed(2)})`;
      ctx.beginPath(); ctx.arc(pt.x, pt.y, pt.s, 0, Math.PI * 2); ctx.fill();
    }

    if (s.mode === 1) {
      ctx.fillStyle = "rgba(56, 189, 248, 0.12)";
      ctx.fillRect(0, 0, canvas.width, canvas.height);
    }

    ctx.restore();
  }

  async function loop() {
    if (!busy && state) {
      busy = true;
      try {
        state = await api(`/api/step?in=${inputMask()}&n=2`);
        render();
      } catch (e) {
        console.error(e);
      } finally {
        busy = false;
      }
    }
    requestAnimationFrame(loop);
  }

  loadLevel(0).then(() => requestAnimationFrame(loop));
})();
