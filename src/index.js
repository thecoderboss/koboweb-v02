export default {
  async fetch(request, env) {
    const url = new URL(request.url);

    // 1. SAVE FORM SUBMISSION & REDIRECT TO /thanks
    if (request.method === "POST" && url.pathname === "/submit") {
      const formData = await request.formData();
      const nickname = (formData.get("nickname") || "ANONYMOUS_PILOT").trim();
      const suggestion = (formData.get("suggestion") || "").trim();

      if (suggestion.length > 0) {
        const key = `idea_${Date.now()}`;
        const data = JSON.stringify({
          nickname: nickname,
          suggestion: suggestion,
          time: new Date().toUTCString()
        });
        await env.IDEAS_KV.put(key, data);
      }

      return Response.redirect(`${url.origin}/thanks`, 303);
    }

    // 2. SECRET ADMIN PAGE TO VIEW SUBMISSIONS
    if (request.method === "GET" && url.pathname === "/admin") {
      if (!env.ADMIN_KEY || url.searchParams.get("key") !== env.ADMIN_KEY) {
        return new Response("ACCESS DENIED", { status: 403 });
      }

      const list = await env.IDEAS_KV.list();
      let html = `<html><body style="font-family:monospace; padding:20px;">`;
      html += `<h2>KOBOWEB INCOMING TRANSMISSIONS (${list.keys.length})</h2><hr>`;

      for (const item of list.keys) {
        const raw = await env.IDEAS_KV.get(item.name);
        if (raw) {
          const entry = JSON.parse(raw);
          html += `<p><b>PILOT:</b> ${escapeHtml(entry.nickname)}<br>`;
          html += `<b>TIME:</b> ${entry.time}<br>`;
          html += `<b>DATA:</b> ${escapeHtml(entry.suggestion)}</p><hr>`;
        }
      }

      html += `</body></html>`;
      return new Response(html, {
        headers: { "Content-Type": "text/html; charset=UTF-8" }
      });
    }

    // 3. SERVE ALL YOUR NORMAL HTML PAGES & GAMES AUTOMATICALLY!
    return env.ASSETS.fetch(request);
  }
};

function escapeHtml(str) {
  return str.replace(/[&<>"']/g, m => ({
    '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;', "'": '&#39;'
  }[m]));
}
