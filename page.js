// SPDX-License-Identifier: GPL-3.0-only
// What every page shares: the bar at the top, light and dark, the installed (desktop) version.
const root = new URL(".", import.meta.url).href;
const t = localStorage.getItem("tendril-theme") || (matchMedia("(prefers-color-scheme: dark)").matches ? "dark" : "light");
document.documentElement.dataset.theme = t;
export const isDark = () => document.documentElement.dataset.theme === "dark";
const here = document.body.dataset.page;
const nav = document.createElement("nav");
nav.innerHTML = `<a class="home" href="${root}"><img id="mark" src="${root}logo${isDark() ? "" : "-light"}.png" alt=""><span>tendril</span></a>` +
  [["play", "Play"], ["patch", "Patches"], ["hand", "Phone"], ["manual", "Manual"], ["install", "Install"]].map(([k, n]) => `<a href="${root}${k}/"${k === here ? ' aria-current="page"' : ""}>${n}</a>`).join("") +
  `<button class="round" type="button" id="theme" aria-label="Switch between light and dark"><svg width="18" height="18" viewBox="0 0 18 18"><circle cx="9" cy="9" r="7" fill="none" stroke="currentColor" stroke-width="1.6"/><path d="M9 2a7 7 0 0 1 0 14z" fill="currentColor"/></svg></button>`;
document.body.prepend(nav);
document.getElementById("theme").onclick = () => { const d = isDark() ? "light" : "dark"; document.documentElement.dataset.theme = d; localStorage.setItem("tendril-theme", d); document.getElementById("mark").src = `${root}logo${d === "dark" ? "" : "-light"}.png`; dispatchEvent(new Event("theme")); };
if ("serviceWorker" in navigator && location.protocol === "https:") navigator.serviceWorker.register(root + "sw.js").catch(() => {});
