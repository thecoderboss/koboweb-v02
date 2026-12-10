// Register Exclusive #241 Blink (Unobtainable in Packs — Earned Only via Live Arena!)
const ARENA_BLINK = {
  id: "b_arena_241",
  name: "ARENA OVERLORD",
  rar: "TRANSCENDENT",
  sell: 1e100,
  w: 0,
  secret: true,
  arenaOnly: true,
  art: `<svg width="94" height="94" viewBox="0 0 100 100" style="display:block;margin:0 auto;overflow:visible;">
    <defs>
      <linearGradient id="g_arena" x1="0" y1="0" x2="1" y2="1"><stop offset="0%" stop-color="#ff0055"/><stop offset="50%" stop-color="#fde047"/><stop offset="100%" stop-color="#00ffcc"/></linearGradient>
    </defs>
    <g class="aura-spin"><circle cx="50" cy="52" r="46" fill="none" stroke="#fde047" stroke-width="3" stroke-dasharray="10 5"/><circle cx="50" cy="6" r="4" fill="#ff0055"/><circle cx="50" cy="98" r="4" fill="#00ffcc"/></g>
    <g class="blink-body">
      <polygon points="18,30 8,10 34,22" fill="#fde047" stroke="#fff" stroke-width="2"/><polygon points="82,30 92,10 66,22" fill="#fde047" stroke="#fff" stroke-width="2"/>
      <polygon points="50,14 84,36 76,82 24,82 16,36" fill="url(#g_arena)" stroke="#fff" stroke-width="3"/>
      <polygon points="28,20 36,4 50,16 64,4 72,20" fill="#fde047" stroke="#fff" stroke-width="2"/>
      <g class="blink-eyes"><rect x="24" y="44" width="52" height="11" rx="5.5" fill="#090c10" stroke="#fff" stroke-width="2"/><rect x="30" y="47" width="40" height="5" rx="2.5" fill="#00ffcc"/></g>
      <path d="M38 66 Q50 76 62 66" stroke="#fff" stroke-width="4" stroke-linecap="round" fill="none"/>
    </g>
  </svg>`
};
if (typeof ALL_BLINKS !== "undefined" && !ALL_BLINKS.some(b => b.id === "b_arena_241")) {
  ALL_BLINKS.push(ARENA_BLINK);
  if (typeof updateHUD === "function") updateHUD();
}

let sbClient = null, mpChan = null, mpLobbyChan = null, mpRoom = "", mpRole = 0;
let mpMyName = "", mpOppName = "", mpMyScore = 0, mpOppScore = 0;
let mpMyBlink = "", mpOppBlink = "", mpRound = 0, mpSec = 15, mpTimer = null;

function getSB() {
  if (!sbClient && window.supabase) {
    sbClient = window.supabase.createClient(SB_URL, SB_KEY);
  }
  return sbClient;
}

function mpGetName() {
  return (curUser || document.getElementById("user-in").value || ("Player_" + Math.floor(100 + Math.random() * 900))).trim();
}

function mpFindMatch() {
  const sb = getSB();
  if (!sb) { document.getElementById("mp-status").textContent = "Loading WebSocket engine... try again in 1s!"; return; }
  mpLeave(true);
  mpMyName = mpGetName();
  document.getElementById("mp-status").textContent = "🌐 Scanning live WebSocket lobby...";

  let matched = false;
  mpLobbyChan = sb.channel("blinket_global_lobby", { config: { broadcast: { self: false } } });
  mpLobbyChan.on("broadcast", { event: "seeking" }, ({ payload }) => {
    if (matched || !payload || payload.name === mpMyName) return;
    matched = true;
    const room = payload.room;
    mpLobbyChan.send({ type: "broadcast", event: "accept", payload: { room, joiner: mpMyName, host: payload.name } });
    sb.removeChannel(mpLobbyChan); mpLobbyChan = null;
    mpJoinRoom(room, 2, payload.name);
  });
  mpLobbyChan.on("broadcast", { event: "accept" }, ({ payload }) => {
    if (matched || !payload || payload.host !== mpMyName) return;
    matched = true;
    sb.removeChannel(mpLobbyChan); mpLobbyChan = null;
    mpJoinRoom(payload.room, 1, payload.joiner);
  });
  mpLobbyChan.subscribe(() => {
    const myRoom = String(Math.floor(100000 + Math.random() * 900000));
    document.getElementById("mp-status").innerHTML = `In Live Queue as <strong style="color:#3fb950;">${mpMyName}</strong> — Waiting for opponent...`;
    document.getElementById("mp-lobby").style.display = "none";
    document.getElementById("mp-stage").style.display = "block";
    document.getElementById("mp-stage").innerHTML = `<div style="font-size:18px; font-weight:800; margin-bottom:10px;">🌐 Searching for Online Opponent...</div><div style="color:#8b949e; margin-bottom:14px;">Have your friend click <strong>FIND ONLINE MATCH</strong> right now!</div><button class="btn" onclick="mpLeave()">Cancel</button>`;
    const ping = setInterval(() => {
      if (matched || !mpLobbyChan) { clearInterval(ping); return; }
      mpLobbyChan.send({ type: "broadcast", event: "seeking", payload: { room: myRoom, name: mpMyName } });
    }, 1000);
  });
}

function mpCreatePrivate() {
  const sb = getSB();
  if (!sb) return;
  mpLeave(true);
  mpMyName = mpGetName();
  const pin = String(Math.floor(1000 + Math.random() * 9000));
  document.getElementById("mp-status").innerHTML = `Private PIN: <strong style="color:#fde047; font-size:16px;">${pin}</strong>`;
  mpJoinRoom("PRIV_" + pin, 1, "");
}

function mpJoinPrivate() {
  const sb = getSB();
  const pin = (document.getElementById("mp-code-in").value || "").trim();
  if (!sb || pin.length !== 4) { document.getElementById("mp-status").textContent = "Enter a 4-digit PIN!"; return; }
  mpLeave(true);
  mpMyName = mpGetName();
  mpJoinRoom("PRIV_" + pin, 2, "");
}
function mpJoinRoom(room, role, oppName) {
  const sb = getSB();
  mpRoom = room; mpRole = role; mpOppName = oppName;
  mpMyScore = 0; mpOppScore = 0; mpMyBlink = ""; mpOppBlink = ""; mpRound = 0;
  document.getElementById("mp-lobby").style.display = "none";
  document.getElementById("mp-stage").style.display = "block";

  mpChan = sb.channel("blinket_live_" + room, { config: { broadcast: { self: false } } });
  mpChan.on("broadcast", { event: "hello" }, ({ payload }) => {
    mpOppName = payload.name;
    if (mpRole === 1 && mpRound === 0) {
      mpChan.send({ type: "broadcast", event: "hello", payload: { name: mpMyName } });
      mpStartRound(1);
    }
  });
  mpChan.on("broadcast", { event: "round" }, ({ payload }) => {
    if (payload.round !== mpRound) mpStartRound(payload.round);
  });
  mpChan.on("broadcast", { event: "score" }, ({ payload }) => {
    mpOppScore = payload.score;
    mpRender();
  });
  mpChan.on("broadcast", { event: "blink" }, ({ payload }) => {
    mpOppBlink = payload.blinkId;
    mpRender();
    if (mpRole === 1 && mpMyBlink && mpOppBlink && mpRound === 2) {
      setTimeout(() => mpStartRound(2.5), 600);
    }
  });
  mpChan.subscribe(() => {
    mpChan.send({ type: "broadcast", event: "hello", payload: { name: mpMyName } });
    if (mpRole === 2 && oppName) mpStartRound(1);
    else mpRender();
  });
}

function mpStartRound(r) {
  mpRound = r;
  if (mpTimer) clearInterval(mpTimer);
  if (mpRole === 1 && mpChan) {
    mpChan.send({ type: "broadcast", event: "round", payload: { round: r } });
  }
  if (r === 1 || r === 3) {
    mpSec = 15;
    mpTimer = setInterval(() => {
      mpSec--;
      const tEl = document.getElementById("mp-time");
      if (tEl) tEl.textContent = mpSec;
      if (mpSec <= 0) {
        clearInterval(mpTimer);
        if (mpRole === 1) mpStartRound(r === 1 ? 2 : 4);
      }
    }, 1000);
  }
  if (r === 2.5) {
    const pwr = id => {
      const b = ALL_BLINKS.find(x => x.id === id);
      if (!b) return 10;
      const base = { Uncommon: 20, Rare: 50, Epic: 100, Legendary: 180, Chroma: 300, UNIQUE: 450, MYSTICAL: 650, TRANSCENDENT: 999 }[b.rar] || 20;
      const tier = Number((b.id.split("_")[1]) || 0);
      return base + tier * 15;
    };
    if (pwr(mpMyBlink) >= pwr(mpOppBlink)) {
      mpMyScore += 250;
      if (mpChan) mpChan.send({ type: "broadcast", event: "score", payload: { score: mpMyScore } });
    }
    playFanfare(true);
    if (mpRole === 1) setTimeout(() => mpStartRound(3), 4200);
  }
  if (r === 4) {
    const wonMatch = mpMyScore >= mpOppScore;
    if (wonMatch) {
      owned["b_arena_241"] = (owned["b_arena_241"] || 0) + 1;
      playFanfare(true);
    }
    if (tokenExp === 0) { tokens += 10000; checkInfinityRollover(); }
    updateHUD(); saveLocal();
    if (curUser && curPass) saveCloud();
  }
  mpRender();
}

function mpTap() {
  mpMyScore += 1;
  playTone(640 + Math.random() * 140, 0.04, "triangle");
  if (mpChan) mpChan.send({ type: "broadcast", event: "score", payload: { score: mpMyScore } });
  mpRender();
}

function mpPickBlink(bId) {
  mpMyBlink = bId;
  playTone(880, 0.12, "sine");
  if (mpChan) mpChan.send({ type: "broadcast", event: "blink", payload: { blinkId: bId } });
  mpRender();
  if (mpRole === 1 && mpMyBlink && mpOppBlink && mpRound === 2) {
    setTimeout(() => mpStartRound(2.5), 600);
  }
}

function mpLeave(silent = false) {
  const sb = getSB();
  if (mpTimer) clearInterval(mpTimer);
  if (sb && mpChan) { sb.removeChannel(mpChan); mpChan = null; }
  if (sb && mpLobbyChan) { sb.removeChannel(mpLobbyChan); mpLobbyChan = null; }
  mpRoom = ""; mpRound = 0;
  if (!silent) {
    document.getElementById("mp-stage").style.display = "none";
    document.getElementById("mp-lobby").style.display = "flex";
    document.getElementById("mp-status").textContent = "Ready for live WebSocket battle!";
  }
}

function mpRender() {
  const st = document.getElementById("mp-stage");
  if (mpRound === 0) {
    const pin = mpRoom.startsWith("PRIV_") ? mpRoom.replace("PRIV_", "") : mpRoom;
    st.innerHTML = `<div style="font-size:18px; font-weight:800; margin-bottom:8px;">⏳ Waiting for Opponent...</div>
      <div style="color:#8b949e; margin-bottom:14px;">Room PIN: <strong style="color:#fde047; font-size:18px;">${pin}</strong></div>
      <button class="btn" onclick="mpLeave()">Cancel</button>`;
  } else if (mpRound === 1) {
    const total = Math.max(1, mpMyScore + mpOppScore);
    const pct = Math.min(92, Math.max(8, Math.round((mpMyScore / total) * 100)));
    st.innerHTML = `<div style="color:#3fb950; font-weight:900;">ROUND 1 OF 3: LIVE TUG-OF-WAR (<span id="mp-time">${mpSec}</span>s)</div>
      <div style="display:flex; justify-content:space-between; font-weight:800; margin:10px 0 4px;">
        <span style="color:#58a6ff;">${mpMyName}: ${mpMyScore}</span><span style="color:#f778ba;">${mpOppName || "Opponent"}: ${mpOppScore}</span>
      </div>
      <div style="width:100%; height:16px; background:#f778ba; border-radius:99px; overflow:hidden; margin-bottom:14px; border:1px solid #fff;">
        <div style="width:${pct}%; height:100%; background:#58a6ff; transition:width 0.08s linear;"></div>
      </div>
      <button class="spam-btn" style="width:100%; max-width:340px;" onclick="mpTap()">⚡ PUSH BAR! (+1)</button>`;
  } else if (mpRound === 2) {
    if (mpMyBlink) {
      st.innerHTML = `<div style="color:#a371f7; font-weight:900;">ROUND 2 OF 3: BLINK CARD CLASH</div><div style="margin:16px 0; color:#8b949e;">Champion locked in! Waiting for ${mpOppName || "opponent"}...</div>`;
    } else {
      const ownedList = ALL_BLINKS.filter(b => (owned[b.id] || 0) > 0).slice(-8);
      const choices = ownedList.length ? ownedList : ALL_BLINKS.slice(0, 4);
      st.innerHTML = `<div style="color:#a371f7; font-weight:900; margin-bottom:10px;">ROUND 2 OF 3: PICK YOUR CHAMPION BLINK!</div>
        <div class="grid-cards">${choices.map(b => `<div class="card r-${b.rar}" style="cursor:pointer;" onclick="mpPickBlink('${b.id}')"><div class="art">${b.art}</div><strong>${b.name}</strong><br><span class="rar-badge">${b.rar}</span></div>`).join("")}</div>`;
    }
  } else if (mpRound === 2.5) {
    const bMe = ALL_BLINKS.find(x => x.id === mpMyBlink) || ALL_BLINKS[0];
    const bOp = ALL_BLINKS.find(x => x.id === mpOppBlink) || ALL_BLINKS[0];
    st.innerHTML = `<div style="color:#fde047; font-weight:900; margin-bottom:12px;">⚔️ BLINK CLASH SHOWDOWN! (+250 PTS TO WINNER) ⚔️</div>
      <div style="display:flex; justify-content:center; align-items:center; gap:18px; flex-wrap:wrap;">
        <div class="card r-${bMe.rar}" style="width:165px;"><div style="font-size:11px; color:#58a6ff;">${mpMyName}</div><div class="art">${bMe.art}</div><strong>${bMe.name}</strong><br><span class="rar-badge">${bMe.rar}</span></div>
        <div style="font-size:26px; font-weight:900; color:#ff0055;">VS</div>
        <div class="card r-${bOp.rar}" style="width:165px;"><div style="font-size:11px; color:#f778ba;">${mpOppName}</div><div class="art">${bOp.art}</div><strong>${bOp.name}</strong><br><span class="rar-badge">${bOp.rar}</span></div>
      </div>`;
  } else if (mpRound === 3) {
    const teamDmg = mpMyScore + mpOppScore;
    st.innerHTML = `<div style="color:#f778ba; font-weight:900;">ROUND 3 OF 3: GLITCH BOSS FINALE (<span id="mp-time">${mpSec}</span>s)</div>
      <div style="margin:8px 0;">Combined Damage: <strong style="color:#fde047;">${teamDmg}</strong> &nbsp;|&nbsp; You: ${mpMyScore} vs ${mpOppScore}</div>
      <button class="spam-btn" style="width:100%; max-width:340px;" onclick="mpTap()">🔥 UNLEASH DAMAGE!</button>`;
  } else if (mpRound === 4) {
    const won = mpMyScore >= mpOppScore;
    st.innerHTML = `<div style="font-size:22px; font-weight:900; color:${won ? '#fde047' : '#58a6ff'}; margin-bottom:8px;">${won ? "🏆 VICTORY! YOU ARE THE ARENA CHAMPION! 🏆" : `⚔️ ${mpOppName} WON THE DUEL! ⚔️`}</div>
      <div style="margin-bottom:10px;">Final Score: <strong>${mpMyName} (${mpMyScore})</strong> vs <strong>${mpOppName} (${mpOppScore})</strong></div>
      ${won ? `<div style="margin:12px auto; max-width:220px;" class="card r-TRANSCENDENT"><div style="font-size:11px; color:#00ffcc; font-weight:800;">NEW #241 BLINK UNLOCKED!</div><div class="art">${ARENA_BLINK.art}</div><strong>${ARENA_BLINK.name}</strong><br><span class="rar-badge">TRANSCENDENT</span></div>` : `<div style="color:#8b949e; font-size:13px; margin-bottom:12px;">Win a live match to unlock the exclusive #241 <strong>ARENA OVERLORD</strong> Blink!</div>`}
      <button class="btn-primary" onclick="mpLeave()">Back to Lobby</button>`;
  }
}
