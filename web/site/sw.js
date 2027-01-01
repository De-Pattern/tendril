// SPDX-License-Identifier: GPL-3.0-only
// The installed version works with no network; with one, it is always the newest.
self.addEventListener("install", () => self.skipWaiting());
self.addEventListener("activate", (e) => e.waitUntil(self.clients.claim()));
self.addEventListener("fetch", (e) => { if (e.request.method !== "GET" || new URL(e.request.url).origin !== location.origin) return; e.respondWith(fetch(e.request).then((r) => { if (r.ok) { const c = r.clone(); caches.open("tendril").then((k) => k.put(e.request, c)); } return r; }).catch(() => caches.match(e.request).then((r) => r || Response.error()))); });
