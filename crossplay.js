let mpRoom = "", mpRole = 0, mpTimer = null, mpPoll = null, mpLocalScore = 0, mpLocalBlink = "", mpSec = 20, mpCurRound = -1;

function mpGetName() {
  return (curUser || document.getElementById("user-in").value || ("Player_" + Math.floor(100 + Math.random() * 900))).trim();
}

async function mpFindMatch() {
  const base = SB_URL.replace(/\/+$/, ""), name = mpGetName();
  document.getElementById("mp-status").textContent = "Searching for online players...";
  try {
    const cutoff = new Date(Date.now() - 90000).toISOString();
    const res = await fetch(`${base}/rest/v1/blinket_rooms?round=eq.0&p2_name=eq.&room_code=not.like.PRIV_*&updated_at=gte.${encodeURIComponent(cutoff)}&order=updated_at.desc&limit=1`, {
      headers: { apikey: SB_KEY, Authorization: `Bearer ${SB_KEY}` }
    });
    const openRooms = await res.json();
    if (openRooms && openRooms.length > 0 && openRooms[0].p1_name !== name) {
      mpRoom = openRooms[0].room_code; mpRole = 2; mpLocalScore = 0; mpLocalBlink = ""; mpCurRound = -1;
      await fetch(`${base}/rest/v1/blinket_rooms?room_code=eq.${mpRoom}`, {
        method: "PATCH",
        headers: { apikey: SB_KEY, Authorization: `Bearer ${SB_KEY}`, "Content-Type": "application/json" },
        body: JSON.stringify({ p2_name: name, round: 1, updated_at: new Date().toISOString() })
      });
      document.getElementById("mp-status").innerHTML = `Matched vs <strong style="color:#f778ba;">${openRooms[0].p1_name}</strong>!`;
      mpStartLoop();
    } else {
      mpRoom = String(Math.floor(100000 + Math.random() * 900000));
      mpRole = 1; mpLocalScore = 0; mpLocalBlink = ""; mpCurRound = -1;
      await fetch(`${base}/rest/v1/blinket_rooms`, {
        method: "POST",
        headers: { apikey: SB_KEY, Authorization: `Bearer ${SB_KEY}`, "Content-Type": "application/json", Prefer: "resolution=merge-duplicates" },
        body: JSON.stringify({ room_code: mpRoom, p1_name: name, p1_score: 0, p1_blink: "", p2_name: "", p2_score: 0, p2_blink: "", round: 0, updated_at: new Date().toISOString() })
      });
      document.getElementById("mp-status").innerHTML = `In Queue as <strong style="color:#3fb950;">${name}</strong> — Waiting for opponent...`;
      mpStartLoop();
    }
  } catch (e) { document.getElementById("mp-status").textContent = "Matchmaking error."; }
}

async function mpCreatePrivate() {
  const base = SB_URL.replace(/\/+$/, ""), pin = String(Math.floor(1000 + Math.random() * 9000));
  mpRoom = "PRIV_" + pin; mpRole = 1; mpLocalScore = 0; mpLocalBlink = ""; mpCurRound = -1;
  document.getElementById("mp-status").innerHTML = `Private Room Code: <strong style="color:#fde047; font-size:16px;">${pin}</strong> (Share with friend!)`;
  await fetch(`${base}/rest/v1/blinket_rooms`, {
    method: "POST",
    headers: { apikey: SB_KEY, Authorization: `Bearer ${SB_KEY}`, "Content-Type": "application/json", Prefer: "resolution=merge-duplicates" },
    body: JSON.stringify({ room_code: mpRoom, p1_name: mpGetName(), p1_score: 0, p1_blink: "", p2_name: "", p2_score: 0, p2_blink: "", round: 0, updated_at: new Date().toISOString() })
  });
  mpStartLoop();
}

async function mpJoinPrivate() {
  const base = SB_URL.replace(/\/+$/, ""), pin = (document.getElementById("mp-code-in").value || "").trim();
  if (pin.length !== 4) { document.getElementById("mp-status").textContent = "Enter a 4-digit code!"; return; }
  const res = await fetch(`${base}/rest/v1/blinket_rooms?room_code=eq.PRIV_${pin}&select=*`, {
    headers: { apikey: SB_KEY, Authorization: `Bearer ${SB_KEY}` }
  });
  const rows = await res.json();
  if (!rows || rows.length === 0) { document.getElementById("mp-status").textContent = "Private room not found!"; return; }
  mpRoom = "PRIV_" + pin; mpRole = 2; mpLocalScore = 0; mpLocalBlink = ""; mpCurRound = -1;
  await fetch(`${base}/rest/v1/blinket_rooms?room_code=eq.${mpRoom}`, {
    method: "PATCH",
    headers: { apikey: SB_KEY, Authorization: `Bearer ${SB_KEY}`, "Content-Type": "application/json" },
    body: JSON.stringify({ p2_name: mpGetName(), round: 1, updated_at: new Date().toISOString() })
  });
  mpStartLoop();
}

function mpStartLoop() {
  document.getElementById("mp-lobby").style.display = "none";
  document.getElementById("mp-stage").style.display = "block";
  if (mpPoll) clearInterval(mpPoll);
  mpSync();
  mpPoll = setInterval(mpSync, 2000);
}

async function mpPushState(extra = {}) {
  if (!mpRoom) return;
  const base = SB_URL.replace(/\/+$/, "");
  const payload = mpRole === 1
    ? Object.assign({ p1_score: mpLocalScore, p1_blink: mpLocalBlink, updated_at: new Date().toISOString() }, extra)
    : Object.assign({ p2_score: mpLocalScore, p2_blink: mpLocalBlink, updated_at: new Date().toISOString() }, extra);
  await fetch(`${base}/rest/v1/blinket_rooms?room_code=eq.${mpRoom}`, {
    method: "PATCH",
    headers: { apikey: SB_KEY, Authorization: `Bearer ${SB_KEY}`, "Content-Type": "application/json" },
    body: JSON.stringify(payload)
  });
}
function mpTap() {
  mpLocalScore += 1;
  playTone(620 + Math.random() * 140, 0.05, "triangle");
  const el = document.getElementById("mp-my-pts");
  if (el) el.textContent = mpLocalScore;
}

function mpPickBlink(bId) {
  mpLocalBlink = bId;
  const b = ALL_BLINKS.find(x => x.id === bId);
  const rarBonus = { Uncommon: 10, Rare: 25, Epic: 50, Legendary: 100, Chroma: 200, UNIQUE: 350, MYSTICAL: 500 }[b ? b.rar : "Uncommon"] || 10;
  mpLocalScore += rarBonus;
  playFanfare(false);
  mpPushState();
  mpSync();
}

function mpLeave() {
  if (mpPoll) clearInterval(mpPoll);
  if (mpTimer) clearInterval(mpTimer);
  mpRoom = ""; mpCurRound = -1;
  document.getElementById("mp-stage").style.display = "none";
  document.getElementById("mp-lobby").style.display = "flex";
  document.getElementById("mp-status").textContent = "Ready to search for online players!";
}

async function mpSync() {
  if (!mpRoom) return;
  const base = SB_URL.replace(/\/+$/, ""), st = document.getElementById("mp-stage");
  try {
    const res = await fetch(`${base}/rest/v1/blinket_rooms?room_code=eq.${mpRoom}&select=*`, {
      headers: { apikey: SB_KEY, Authorization: `Bearer ${SB_KEY}` }
    });
    const rows = await res.json();
    if (!rows || rows.length === 0) return;
    const r = rows[0];
    const p1s = Number(r.p1_score) || 0, p2s = Number(r.p2_score) || 0;

    // Waiting Lobby
    if (r.round === 0) {
      const codeLabel = mpRoom.startsWith("PRIV_") ? `Private PIN: <strong style="color:#fde047;">${mpRoom.replace("PRIV_", "")}</strong>` : "Public Matchmaking Queue";
      st.innerHTML = `<div style="font-size:18px; font-weight:800; margin-bottom:8px;">⏳ Waiting for Opponent...</div>
        <div style="color:#8b949e; margin-bottom:14px;">${codeLabel} • Have your friend join on Kobo or PC!</div>
        <button class="btn" onclick="mpLeave()">Cancel</button>`;
      return;
    }

    // Round Transition Setup
    if (r.round !== mpCurRound) {
      mpCurRound = r.round;
      if (mpTimer) clearInterval(mpTimer);
      if (r.round === 1 || r.round === 3) {
        mpSec = 20;
        mpTimer = setInterval(async () => {
          mpSec--;
          const tEl = document.getElementById("mp-time");
          if (tEl) tEl.textContent = mpSec;
          await mpPushState();
          if (mpSec <= 0) {
            clearInterval(mpTimer);
            if (mpRole === 1) await mpPushState({ round: r.round + 1 });
          }
        }, 1000);
      }
      if (r.round === 4) {
        if (mpPoll) clearInterval(mpPoll);
        const reward = 5000;
        if (tokenExp === 0) { tokens += reward; checkInfinityRollover(); }
        updateHUD(); saveLocal();
      }
    }

    // ROUND 1: 20s Tap Sprint
    if (r.round === 1) {
      st.innerHTML = `<div style="color:#3fb950; font-weight:900;">ROUND 1 OF 3: 20s TAP SPRINT (<span id="mp-time">${mpSec}</span>s)</div>
        <div style="margin:10px 0; font-size:15px;"><strong>${r.p1_name}</strong>: ${mpRole === 1 ? mpLocalScore : p1s} pts &nbsp;🆚&nbsp; <strong>${r.p2_name}</strong>: ${mpRole === 2 ? mpLocalScore : p2s} pts</div>
        <button class="spam-btn" style="width:100%; max-width:340px;" onclick="mpTap()">⚡ TAP FAST! (<span id="mp-my-pts">${mpLocalScore}</span>)</button>`;
    }

    // ROUND 2: Blink Card Clash
    if (r.round === 2) {
      if (r.p1_blink && r.p2_blink && mpRole === 1) await mpPushState({ round: 3 });
      if (mpLocalBlink) {
        st.innerHTML = `<div style="color:#a371f7; font-weight:900;">ROUND 2 OF 3: BLINK CARD CLASH</div>
          <div style="margin:14px 0; color:#8b949e;">Locked in! Waiting for opponent to pick their Blink...</div>`;
      } else {
        const myBlinks = ALL_BLINKS.filter(b => (owned[b.id] || 0) > 0).slice(-8);
        const choices = myBlinks.length ? myBlinks : ALL_BLINKS.slice(0, 4);
        st.innerHTML = `<div style="color:#a371f7; font-weight:900; margin-bottom:10px;">ROUND 2 OF 3: PICK YOUR CHAMPION BLINK!</div>
          <div class="grid-cards">${choices.map(b => `<div class="card r-${b.rar}" style="cursor:pointer;" onclick="mpPickBlink('${b.id}')"><div class="art">${b.art}</div><strong>${b.name}</strong><br><span class="rar-badge">${b.rar}</span></div>`).join("")}</div>`;
      }
    }

    // ROUND 3: Co-op Glitch Boss
    if (r.round === 3) {
      const totalDmg = (mpRole === 1 ? mpLocalScore : p1s) + (mpRole === 2 ? mpLocalScore : p2s);
      st.innerHTML = `<div style="color:#f778ba; font-weight:900;">ROUND 3 OF 3: CO-OP BOSS RAID (<span id="mp-time">${mpSec}</span>s)</div>
        <div style="margin:8px 0;">Combined Team Score: <strong style="color:#fde047;">${totalDmg}</strong></div>
        <button class="spam-btn" style="width:100%; max-width:340px;" onclick="mpTap()">🔥 ATTACK BOSS! (<span id="mp-my-pts">${mpLocalScore}</span>)</button>`;
    }

    // ROUND 4: Final Showdown Results
    if (r.round >= 4) {
      const b1 = ALL_BLINKS.find(x => x.id === r.p1_blink), b2 = ALL_BLINKS.find(x => x.id === r.p2_blink);
      const winner = p1s === p2s ? "TIE MATCH!" : (p1s > p2s ? `${r.p1_name} WINS!` : `${r.p2_name} WINS!`);
      st.innerHTML = `<div style="font-size:22px; font-weight:900; color:#fde047; margin-bottom:8px;">🏆 ${winner} 🏆</div>
        <div style="margin-bottom:12px;"><strong>${r.p1_name}</strong>: ${p1s} pts (${b1 ? b1.name : "No Blink"}) &nbsp;|&nbsp; <strong>${r.p2_name}</strong>: ${p2s} pts (${b2 ? b2.name : "No Blink"})</div>
        <div style="color:#3fb950; font-size:13px; margin-bottom:14px;">+5,000 Match Participation Tokens Awarded!</div>
        <button class="btn-primary" onclick="mpLeave()">Back to Arena</button>`;
    }
  } catch (e) {}
}
