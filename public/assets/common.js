// Israa Bus — shared front-end helpers
const IB = (() => {
  const ICONS = {
    bus: `<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.7" stroke-linecap="round" stroke-linejoin="round"><rect x="4" y="3" width="16" height="15" rx="3"/><path d="M4 11h16M8 3v0M9 6h6"/><circle cx="8" cy="14.5" r="1"/><circle cx="16" cy="14.5" r="1"/><path d="M6 18v2.5M18 18v2.5"/></svg>`,
    pin: `<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.7" stroke-linecap="round" stroke-linejoin="round"><path d="M12 21s-7-6.2-7-11.5A7 7 0 0 1 19 9.5C19 14.8 12 21 12 21z"/><circle cx="12" cy="9.5" r="2.6"/></svg>`,
    clock: `<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.7" stroke-linecap="round"><circle cx="12" cy="12" r="9"/><path d="M12 7v5l3.5 2"/></svg>`,
    user: `<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.7" stroke-linecap="round"><circle cx="12" cy="8" r="4"/><path d="M4 21c1.5-4 4.5-6 8-6s6.5 2 8 6"/></svg>`,
    wheel: `<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.7" stroke-linecap="round"><circle cx="12" cy="12" r="9"/><circle cx="12" cy="12" r="2.2"/><path d="M3.5 10.5c3 .8 5.5.8 8.5.8s5.5 0 8.5-.8M12 14.2V21M10 13.2 5 18.5M14 13.2l5 5.3"/></svg>`,
    shield: `<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.7" stroke-linecap="round" stroke-linejoin="round"><path d="M12 3 4.5 6v5.5c0 4.6 3.2 8.4 7.5 9.5 4.3-1.1 7.5-4.9 7.5-9.5V6z"/><path d="m9 12 2.2 2.2L15.5 10"/></svg>`,
    check: `<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><circle cx="12" cy="12" r="9"/><path d="m8 12.5 2.8 2.8L16.5 9.5"/></svg>`,
    flag: `<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.7" stroke-linecap="round" stroke-linejoin="round"><path d="M5 21V4M5 4h11l-2 4 2 4H5"/></svg>`,
  };

  const STATUS = {
    assigned: "تم تخصيص الباص",
    enroute: "في الطريق",
    waiting: "وصل — ينتظر",
    departed: "انطلق للجامعة",
    completed: "مكتملة",
    cancelled: "ملغاة",
  };

  // ---- schedule helpers. Times are written like the official schedule:
  // 06:00-11:59 morning (ص), 12:00-05:59 afternoon (م)
  function toMin(t) {
    const [h, m] = String(t).split(":").map(Number);
    return (h < 6 ? h + 12 : h) * 60 + m;
  }
  function timeLabel(t) {
    const [h, m] = String(t).split(":").map(Number);
    return `${h}:${String(m).padStart(2, "0")} ${h >= 6 && h < 12 ? "ص" : "م"}`;
  }
  function sortedTimes(times) { return [...(times || [])].sort((a, b) => toMin(a) - toMin(b)); }
  function nextTime(times) {
    const d = new Date(), now = d.getHours() * 60 + d.getMinutes();
    return sortedTimes(times).find(t => toMin(t) >= now) || null;
  }
  function timesChips(times) {
    if (!times || !times.length) return `<span class="muted">لا يوجد مواعيد</span>`;
    const next = nextTime(times), d = new Date(), now = d.getHours() * 60 + d.getMinutes();
    return `<div class="times">${sortedTimes(times).map(t =>
      `<span class="time ${t === next ? "next" : toMin(t) < now ? "past" : ""}">${timeLabel(t)}</span>`).join("")}</div>`;
  }
  function nextLabel(times) {
    const n = nextTime(times);
    return n ? `الرحلة القادمة ${timeLabel(n)}` : "انتهت رحلات اليوم";
  }
  function routeList(stops) {
    if (!stops || !stops.length) return "";
    return `<ol class="route">${stops.map((s, i) =>
      `<li class="${i === stops.length - 1 ? "end" : i === 0 ? "start" : ""}">${esc(s)}</li>`).join("")}</ol>`;
  }

  // ---- live map (Leaflet + OpenStreetMap). Needs internet for the map tiles.
  function createMap(elId, center = [31.95, 35.91], zoom = 11) {
    if (!window.L) return null;
    const map = L.map(elId, { zoomControl: true, attributionControl: true }).setView(center, zoom);
    L.tileLayer("https://tile.openstreetmap.org/{z}/{x}/{y}.png", {
      maxZoom: 19, attribution: "&copy; OpenStreetMap",
    }).addTo(map);
    const markers = new Map();
    let fitted = false;
    const icon = L.divIcon({ className: "bus-pin", html: `<div>${ICONS.bus}</div>`, iconSize: [40, 40], iconAnchor: [20, 20] });
    return {
      map,
      // list: [{id, lat, lng, label}]
      setBuses(list) {
        const seen = new Set();
        for (const b of list) {
          seen.add(b.id);
          let m = markers.get(b.id);
          if (!m) { m = L.marker([b.lat, b.lng], { icon }).addTo(map); markers.set(b.id, m); }
          else m.setLatLng([b.lat, b.lng]);
          m.bindTooltip(b.label, { permanent: list.length <= 3, direction: "top", offset: [0, -18] });
        }
        for (const [id, m] of markers) if (!seen.has(id)) { map.removeLayer(m); markers.delete(id); }
        if (list.length && !fitted) {
          fitted = true;
          if (list.length === 1) map.setView([list[0].lat, list[0].lng], 14);
          else map.fitBounds(L.latLngBounds(list.map(b => [b.lat, b.lng])).pad(0.3));
        }
      },
      destroy() { map.remove(); },
    };
  }
  function agoText(ms) {
    const s = Math.max(0, Math.round((Date.now() - ms) / 1000));
    if (s < 60) return `قبل ${s} ثانية`;
    return `قبل ${Math.round(s / 60)} دقيقة`;
  }

  const CONTACT = { movement: ["0798872267", "0798872268"], complaints: "0776200005" };

  function badge(st) { return `<span class="badge b-${st}">${STATUS[st] || st}</span>`; }

  function esc(s) {
    return String(s ?? "").replace(/[&<>"']/g, c => ({ "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;", "'": "&#39;" }[c]));
  }

  function fmt(sec) {
    sec = Math.max(0, Math.round(sec));
    const m = Math.floor(sec / 60), s = sec % 60;
    return `${String(m).padStart(2, "0")}:${String(s).padStart(2, "0")}`;
  }

  function fmtClock(ms) {
    if (!ms) return "—";
    return new Date(ms).toLocaleTimeString("ar-JO", { hour: "2-digit", minute: "2-digit" });
  }

  // a stable anonymous id for the student's phone (no login needed)
  function deviceId() {
    let id = localStorage.getItem("ib_device");
    if (!id) {
      const a = new Uint8Array(16);
      crypto.getRandomValues(a);
      id = "d" + Array.from(a, b => b.toString(16).padStart(2, "0")).join("");
      localStorage.setItem("ib_device", id);
    }
    return id;
  }

  // ---- auth token (per role)
  const tokenKey = role => `ib_token_${role}`;
  const getToken = role => localStorage.getItem(tokenKey(role));
  const setToken = (role, t) => t ? localStorage.setItem(tokenKey(role), t) : localStorage.removeItem(tokenKey(role));

  async function api(path, { method = "GET", body, role } = {}) {
    const headers = {};
    if (body !== undefined) headers["Content-Type"] = "application/json";
    if (role && getToken(role)) headers["Authorization"] = "Bearer " + getToken(role);
    let res;
    try {
      res = await fetch(path, { method, headers, body: body !== undefined ? JSON.stringify(body) : undefined, cache: "no-store" });
    } catch (e) {
      throw Object.assign(new Error("تعذر الاتصال بالخادم"), { status: 0 });
    }
    let data = {};
    try { data = await res.json(); } catch (e) { }
    if (!res.ok) {
      const err = new Error(data.error || "حدث خطأ");
      err.status = res.status;
      if (res.status === 401 && role) { setToken(role, null); if (IB.onLogout) IB.onLogout(); }
      throw err;
    }
    return data;
  }

  let toastTimer;
  function toast(msg, isErr = false) {
    let el = document.querySelector(".toast");
    if (!el) { el = document.createElement("div"); el.className = "toast"; document.body.appendChild(el); }
    el.textContent = msg;
    el.classList.toggle("err", isErr);
    el.classList.add("show");
    clearTimeout(toastTimer);
    toastTimer = setTimeout(() => el.classList.remove("show"), 3200);
  }

  // short "ding" when something important happens
  function ding() {
    try {
      const ctx = new (window.AudioContext || window.webkitAudioContext)();
      [880, 1175].forEach((f, i) => {
        const o = ctx.createOscillator(), g = ctx.createGain();
        o.frequency.value = f; o.type = "sine";
        g.gain.setValueAtTime(.0001, ctx.currentTime + i * .18);
        g.gain.exponentialRampToValueAtTime(.25, ctx.currentTime + i * .18 + .02);
        g.gain.exponentialRampToValueAtTime(.0001, ctx.currentTime + i * .18 + .35);
        o.connect(g).connect(ctx.destination);
        o.start(ctx.currentTime + i * .18); o.stop(ctx.currentTime + i * .18 + .4);
      });
      if (navigator.vibrate) navigator.vibrate([200, 100, 200]);
    } catch (e) { }
  }

  // countdown ring markup + updater
  function ring(id, cls = "") {
    const r = 92, c = 2 * Math.PI * r;
    return `<div class="countdown ${cls}" id="${id}">
      <svg viewBox="0 0 210 210"><circle class="track" cx="105" cy="105" r="${r}"/>
      <circle class="prog" cx="105" cy="105" r="${r}" stroke-dasharray="${c}" stroke-dashoffset="0"/></svg>
      <div class="val"><b>--:--</b><small></small></div></div>`;
  }
  function setRing(id, remainingSec, totalSec, caption) {
    const el = document.getElementById(id);
    if (!el) return;
    const c = 2 * Math.PI * 92;
    const frac = totalSec > 0 ? Math.max(0, Math.min(1, remainingSec / totalSec)) : 0;
    el.querySelector(".prog").style.strokeDashoffset = String(c * (1 - frac));
    el.querySelector(".val b").textContent = fmt(remainingSec);
    if (caption !== undefined) el.querySelector(".val small").textContent = caption;
  }

  // header + footer shared by all pages
  function chrome(active) {
    const links = [["index.html", "الطالب"], ["driver.html", "السائق"], ["admin.html", "مسؤول الحركة"]];
    const top = document.createElement("div");
    top.innerHTML = `
    <div class="topbar"><div class="container">
      <nav class="toplinks">${links.map(([h, t], i) =>
        `${i ? '<span class="sep">|</span>' : ""}<a href="${h}" class="${active === h ? "active" : ""}">${t}</a>`).join("")}
      </nav>
      <div class="who" id="who"></div>
    </div></div>
    <header class="brandbar"><div class="container">
      <a class="logo" href="index.html" aria-label="Israa Bus">
        <img src="assets/icon.svg" alt="">
        <span class="logo-text"><span class="logo-ar">إسراء <b>باص</b></span><span class="logo-en">ISRAA BUS</span></span>
      </a>
    </div></header>`;
    document.body.prepend(...top.children);
    const foot = document.createElement("footer");
    foot.className = "footer";
    foot.innerHTML = `<div class="container">
      <div class="foot-contacts">
        <span>مسؤول الحركة: ${CONTACT.movement.map(n => `<a href="tel:${n}" dir="ltr">${n}</a>`).join(" · ")}</span>
        <span>للاستفسار والشكاوي: <a href="tel:${CONTACT.complaints}" dir="ltr">${CONTACT.complaints}</a></span>
      </div>
      <b>إسراء باص</b> — Israa Bus · نظام تنظيم مواصلات الطلاب</div>`;
    document.body.appendChild(foot);
  }

  return { createMap, agoText, toMin, timeLabel, sortedTimes, nextTime, timesChips, nextLabel, routeList, CONTACT, ICONS, STATUS, badge, esc, fmt, fmtClock, deviceId, api, getToken, setToken, toast, ding, ring, setRing, chrome, onLogout: null };
})();
