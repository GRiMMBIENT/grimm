// SPDX-License-Identifier: GPL-3.0-only
// GR!MM changes (file names): Copyright (C) 2026 GR!MM
// The manual as a PDF: MANUAL.md (with the screens in docs/screens, see tools/render_manual_screens.py) drawn by Chrome or Edge.
//   npm install marked@12.0.2          (in any folder; set MARKED_DIR to it, or run from it)
//   MARKED_DIR=... node tools/make_manual_pdf.mjs GRIMM-V3.0-manual.pdf
import { createRequire } from "node:module";
import { readFileSync, writeFileSync, mkdtempSync, existsSync } from "node:fs";
import { execFileSync } from "node:child_process";
import { tmpdir } from "node:os";
import { join, resolve, dirname } from "node:path";
import { fileURLToPath, pathToFileURL } from "node:url";

const require = createRequire(join(process.env.MARKED_DIR || process.cwd(), "x.js"));
const { marked, Renderer } = require("marked");

const root = resolve(dirname(fileURLToPath(import.meta.url)), "..");
const out = resolve(process.argv[2] || "GRIMM-manual.pdf");
const md = readFileSync(join(root, "MANUAL.md"), "utf8");
const version = (md.match(/^Version ([0-9.]+)/m) || [, "3.0"])[1];

const slug = (t) => t.toLowerCase().replace(/<[^>]+>/g, "").replace(/[^\p{L}\p{N}\s-]/gu, "").trim().replace(/\s/g, "-");
const r = new Renderer();
r.heading = (text, level) => `<h${level} id="${slug(text)}">${text}</h${level}>\n`;
marked.setOptions({ gfm: true, renderer: r, mangle: false, headerIds: false });

// the GitHub links to the repository's own files become plain text in the PDF
let body = marked.parse(md.replace(/^# GR!MM manual\s*\n+Version [0-9.]+ · for the M-VAVE FM-1\s*\n/, ""));
body = body.replace(/<a href="(?!#|https?:)[^"]*">([^<]*)<\/a>/g, "$1");

const css = `
@page { size: A4; margin: 16mm 15mm 18mm 15mm; @bottom-center { content: "GR!MM V${version} MANUAL  ·  " counter(page); font: 8pt Arial, sans-serif; color: #666; } }
@page :first { @bottom-center { content: ""; } }
* { box-sizing: border-box; }
body { font: 10pt/1.45 "Segoe UI", Arial, sans-serif; color: #1a1a1a; margin: 0; }
.cover { height: 255mm; display: flex; flex-direction: column; justify-content: center; align-items: center; text-align: center; page-break-after: always; }
.cover h1 { font: 700 54pt "Courier New", monospace; letter-spacing: 2px; margin: 0; }
.cover h2 { font: 700 20pt "Courier New", monospace; margin: 6px 0 24px; color: #b02218; }
.cover img { width: 120mm; image-rendering: pixelated; border: 2px solid #111; }
.cover p { max-width: 130mm; color: #555; font-size: 9.5pt; }
h1, h2 { font-family: "Courier New", monospace; color: #b02218; border-bottom: 2px solid #b02218; padding-bottom: 2px; }
h2 { font-size: 17pt; margin: 22px 0 8px; page-break-after: avoid; }
h3 { font-size: 12pt; margin: 16px 0 6px; page-break-after: avoid; }
h2:not(:first-of-type) { page-break-before: auto; }
img { max-width: 100%; height: auto; image-rendering: pixelated; border: 1px solid #222; page-break-inside: avoid; }
p > img { display: block; width: 95mm; margin: 6px 0; }
td img { width: 100%; }
table { border-collapse: collapse; width: 100%; margin: 8px 0; font-size: 9pt; page-break-inside: avoid; }
th, td { border: 1px solid #bbb; padding: 3px 6px; vertical-align: top; text-align: left; }
th { background: #eee; }
code { font: 9pt "Courier New", monospace; background: #f0f0f0; padding: 0 2px; }
hr { border: 0; border-top: 1px solid #ccc; margin: 14px 0; }
li { margin: 2px 0; }
a { color: #1a1a1a; text-decoration: none; }
`;
const cover = `<div class="cover"><h1>GR!MM</h1><h2>V${version} MANUAL</h2>
<img src="${pathToFileURL(join(root, "docs/screens/theme-eye-home.png"))}">
<p style="margin-top:22px"><b>FOR THE M-VAVE FM-1</b></p>
<p>Unofficial firmware. Not made or supported by M-VAVE. Install at your own risk and back up your sounds first. You can always go back to the stock firmware.</p></div>`;
const html = `<!doctype html><html><head><meta charset="utf-8"><title>GR!MM V${version} manual</title><style>${css}</style></head><body>${cover}${body}</body></html>`;

const dir = mkdtempSync(join(tmpdir(), "grimm-manual-"));
const page = join(dir, "manual.html");
// (the screens are found by their absolute file: URLs)
writeFileSync(page, html.replace(/src="docs\//g, `src="${pathToFileURL(join(root, "docs")).href}/`));
const browsers = ["C:/Program Files/Google/Chrome/Application/chrome.exe", "C:/Program Files (x86)/Microsoft/Edge/Application/msedge.exe"];
const exe = process.env.BROWSER || browsers.find(existsSync);
if (!exe) throw new Error("no Chrome or Edge found (set BROWSER)");
execFileSync(exe, ["--headless=new", "--disable-gpu", "--no-pdf-header-footer", `--print-to-pdf=${out}`, `--user-data-dir=${join(dir, "profile")}`, pathToFileURL(page).href], { stdio: "inherit" });
console.log("wrote", out);
