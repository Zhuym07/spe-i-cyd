export async function onRequestPost({request, env}) {
  const reply = status => new Response(null, {status,headers:{"Cache-Control":"no-store"}});
  if (!/^application\/json(?:;|$)/i.test(request.headers.get("Content-Type") || "")) return reply(415);
  const n = Number(request.headers.get("Content-Length"));
  if (!Number.isInteger(n) || n < 1 || n > 160) return reply(413);
  const data = await request.json().catch(() => null);
  if (!data || Object.keys(data).sort().join() !== "id,panel,version" ||
      typeof data.id !== "string" || !/^[0-9A-F]{32}$/.test(data.id) ||
      typeof data.version !== "string" || !/^SPF-I v\d{1,3}\.\d{1,3}\.\d{1,3}$/.test(data.version) ||
      !Number.isInteger(data.panel) || data.panel < 0 || data.panel > 4) return reply(400);
  if (!env.SPF_STATS) return reply(503);
  const day = Math.floor((Date.now()/1000 + 28800) / 86400);
  const db = env.SPF_STATS;
  await db.batch([
    db.prepare("DELETE FROM activity WHERE day < ?").bind(day - 89),
    db.prepare("INSERT OR IGNORE INTO activity(day, device, version, panel) VALUES (?, ?, ?, ?)")
      .bind(day, data.id, data.version, data.panel)
  ]);
  return reply(204);
}
