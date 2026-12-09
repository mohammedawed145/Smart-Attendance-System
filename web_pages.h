/*
  =====================================================================================
   web_pages.h -- the entire dashboard, as one big C++ string (PROGMEM)
  =====================================================================================
  The ESP32 has no filesystem full of .html/.css/.js files by default, so the whole
  page -- markup, styling and behavior -- is written out here as ONE long piece of
  text, baked straight into the firmware and kept in flash (PROGMEM) instead of RAM.
  web_server.h sends this exact text to the browser whenever someone opens
  http://192.168.4.1/. Nothing inside the R"rawliteral( ... )rawliteral" block is
  compiled as C++ -- it is sent to the browser byte for byte.

  Because the ESP32's Wi-Fi is a stand-alone access point with no internet uplink,
  everything here is 100% self-contained: no Google Fonts, no icon-font CDN, no
  external script. Every icon is a hand-drawn inline SVG symbol, and the font is
  the browser/OS's own system font.
  =====================================================================================
*/
#pragma once
#include <Arduino.h>

const char INDEX_HTML[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="en" dir="ltr">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1.0, maximum-scale=1.0, user-scalable=no">
<title>Smart Attendance System &mdash; Dashboard</title>
<style>
:root{ /* global design tokens (colors/shadow/easing) reused everywhere below */
  --bg-0:#0a0e16; --bg-1:#0f1420; --bg-2:#141b2c; /* the three page-background darks */
  --card:rgba(24,30,46,.62); --card-solid:#171f30; --card-2:#1c2538; /* translucent card, opaque card, inner-card tones */
  --border:rgba(255,255,255,.08); --border-hi:rgba(94,130,255,.5); /* default hairline border vs. "highlighted/hover" border */
  --text:#f1f4fa; --muted:#8c96ac; --muted-2:#616d87; /* primary text, secondary/muted text, even dimmer text */
  --accent:#4f7cff; --accent-2:#7c93ff; --blue:#4f8cff; --blue-2:#7c5cff; /* the brand blue/purple palette */
  --green:#22c55e; --yellow:#eab308; --red:#ef4444; /* accepted / warning / rejected colors */
  --shadow:0 10px 30px -10px rgba(0,0,0,.55); /* the soft drop-shadow every card uses */
  --ease:cubic-bezier(.22,1,.36,1); /* the "smooth deceleration" easing curve used in every transition/animation */
}
*{box-sizing:border-box; -webkit-tap-highlight-color:transparent;} /* padding/border inside width everywhere; no mobile tap flash */
html,body{height:100%;} /* let the page fill the full viewport height */
body{
  margin:0; min-height:100%; color:var(--text); /* no default margin; full height; default text color */
  font-family:-apple-system,BlinkMacSystemFont,'Segoe UI',Tahoma,Arial,sans-serif; /* system font stack only (no internet, no web fonts) */
  background:var(--bg-0); /* the darkest background tone */
  overflow-x:hidden; padding:16px; padding-bottom:56px; /* no horizontal scroll; page padding, extra at the bottom for breathing room */
  position:relative; /* so the animated background blobs can be positioned relative to the page */
}
::selection{background:var(--accent);color:#fff;} /* highlight color when the user selects text */
::-webkit-scrollbar{width:10px;} /* custom scrollbar width (WebKit/Chromium) */
::-webkit-scrollbar-track{background:var(--bg-0);} /* scrollbar track matches the page background */
::-webkit-scrollbar-thumb{background:#243049;border-radius:10px;} /* the draggable scrollbar thumb */
::-webkit-scrollbar-thumb:hover{background:#33415f;} /* lighter thumb color on hover */

/* ---------- icon system ---------- */
.ic{width:18px;height:18px;fill:none;stroke:currentColor;stroke-width:2;stroke-linecap:round;stroke-linejoin:round;flex-shrink:0;} /* base size/style for every inline SVG icon */
.ic-lg{width:22px;height:22px;} /* larger icon variant */
.ic-sm{width:14px;height:14px;} /* smaller icon variant */
.badge .ic{width:15px;height:15px;} /* icon size inside a round badge */
.comp-icon .ic{width:20px;height:20px;} /* icon size inside the "component" icon wrapper */
.tab-btn .ic{width:16px;height:16px;} /* icon size inside a tab button */
.stat .ic{width:17px;height:17px;} /* icon size inside a dashboard stat card */

/* ---------- animated background ---------- */
.bg-blob{position:fixed; border-radius:50%; filter:blur(70px); opacity:.30; z-index:0; pointer-events:none;} /* shared blurred-circle look for all 3 blobs; sits behind content and ignores clicks */
.bg-blob.b1{width:420px;height:420px; background:radial-gradient(circle,var(--accent),transparent 70%); /* first blob: blue, top-right */
  top:-120px; right:-100px; animation:float1 16s ease-in-out infinite;} /* positioned off-canvas top-right; slow drifting animation */
.bg-blob.b2{width:380px;height:380px; background:radial-gradient(circle,var(--blue-2),transparent 70%); /* second blob: purple-blue, bottom-left */
  bottom:-140px; left:-120px; animation:float2 20s ease-in-out infinite;} /* positioned off-canvas bottom-left; its own drift animation */
.bg-blob.b3{width:260px;height:260px; background:radial-gradient(circle,var(--green),transparent 70%); /* third blob: green, faint, centered */
  top:40%; left:50%; opacity:.14; animation:float3 24s ease-in-out infinite;} /* dimmer and slower than the other two */
@keyframes float1{0%,100%{transform:translate(0,0) scale(1);}50%{transform:translate(-40px,40px) scale(1.12);}} /* blob 1's drift path */
@keyframes float2{0%,100%{transform:translate(0,0) scale(1);}50%{transform:translate(40px,-30px) scale(1.1);}} /* blob 2's drift path */
@keyframes float3{0%,100%{transform:translate(-50%,-50%) scale(1);}50%{transform:translate(-40%,-60%) scale(1.2);}} /* blob 3's drift path (already centered via translate -50%) */
@media (prefers-reduced-motion: reduce){ .bg-blob{animation:none!important;} } /* respect the OS "reduce motion" accessibility setting */

.wrap{position:relative; z-index:1; max-width:680px; margin:0 auto;} /* the page's content column, above the background blobs, centered, width-capped */

/* ---------- reveal animation ---------- */
@keyframes riseIn{ from{opacity:0; transform:translateY(16px);} to{opacity:1; transform:translateY(0);} } /* fade-up entrance used on page load */
.reveal{ animation:riseIn .6s var(--ease) both; } /* apply the fade-up entrance to an element */
.d1{animation-delay:.02s;} .d2{animation-delay:.08s;} .d3{animation-delay:.14s;} /* staggered start delays so elements cascade in one after another */
.d4{animation-delay:.20s;} .d5{animation-delay:.26s;} .d6{animation-delay:.32s;} /* more stagger steps */
.d7{animation-delay:.38s;} .d8{animation-delay:.44s;} /* final stagger steps, for the last elements on a page */

/* ---------- header / brand badge icon ---------- */
header{display:flex; align-items:center; gap:14px; padding:4px 4px 16px; justify-content:space-between;} /* top bar: logo+title on the left, status pill on the right */
.brand{display:flex; align-items:center; gap:12px; min-width:0;} /* groups the badge icon + title text together */
.badge-icon{width:46px;height:46px;position:relative; flex-shrink:0; filter:drop-shadow(0 4px 10px rgba(79,124,255,.45)); overflow:hidden;} /* the little animated "ID card" logo's bounding box */
.badge-icon .card{position:absolute; left:4px; top:7px; width:38px; height:32px; border-radius:7px; /* the logo's "ID card" rectangle shape */
  background:linear-gradient(160deg,var(--accent-2),var(--accent)); animation:cardPulse 3.4s ease-in-out infinite;} /* gradient fill plus a slow brightness pulse */
.badge-icon .photo{position:absolute; left:9px; top:13px; width:9px; height:9px; border-radius:50%; background:rgba(255,255,255,.92);} /* the little round "photo" dot on the ID card */
.badge-icon .line{position:absolute; left:21px; height:3px; border-radius:2px; background:rgba(255,255,255,.78);} /* shared style for the 3 "text line" marks on the card */
.badge-icon .line.l1{top:13px; width:14px;} /* first text line's position/width */
.badge-icon .line.l2{top:19px; width:10px;} /* second text line's position/width */
.badge-icon .line.l3{top:25px; width:16px;} /* third text line's position/width */
.badge-icon .scan{position:absolute; left:4px; width:38px; height:2px; top:8px; opacity:0; /* the horizontal "scan beam" that sweeps over the card */
  background:linear-gradient(90deg,transparent,#eaffea,transparent); animation:scanSweep 2.6s ease-in-out infinite;} /* soft green gradient, animated top-to-bottom */
@keyframes cardPulse{0%,100%{filter:brightness(1);}50%{filter:brightness(1.14);}} /* the ID-card's slow brightness breathing */
@keyframes scanSweep{0%{top:8px;opacity:0;}8%{opacity:.95;}50%{top:36px;opacity:.95;}58%{opacity:0;}100%{top:8px;opacity:0;}} /* the scan beam's up-and-fade cycle */
h1{font-size:16.5px; margin:0; font-weight:800; letter-spacing:.2px; line-height:1.25; min-width:0;} /* the "Smart Attendance System" title text */
h1 .sub{display:block; font-size:11px; font-weight:600; color:var(--muted); letter-spacing:1.5px; text-transform:uppercase;} /* the small uppercase subtitle line under the title */
h1 .en{background:linear-gradient(90deg,#fff,var(--accent) 60%,var(--accent-2)); -webkit-background-clip:text; /* clips a gradient to the English-title text shape */
  background-clip:text; color:transparent; background-size:200% auto; animation:shimmer 5s linear infinite;} /* makes the text itself transparent so the gradient shows, then animates it */
@keyframes shimmer{to{background-position:200% center;}} /* slides the gradient across the title text, giving the shimmer effect */

.status-pill{display:flex; align-items:center; gap:7px; background:var(--card); border:1px solid var(--border); /* the little "Online"/connection-state capsule in the header */
  padding:7px 12px; border-radius:999px; font-size:12px; color:var(--muted); backdrop-filter:blur(10px); /* fully rounded pill shape with a frosted-glass blur */
  transition:border-color .3s var(--ease); flex-shrink:0;} /* smooth border color change, never shrinks when space is tight */
.dot-pulse{width:8px;height:8px;border-radius:50%;background:var(--green); box-shadow:0 0 0 0 rgba(34,197,94,.6); /* the small pulsing status dot: green = connected */
  animation:pulseDot 1.8s ease-out infinite;} /* continuous "heartbeat" ring pulse */
.dot-pulse.off{background:var(--red); animation:pulseDotRed 1.2s ease-out infinite;} /* red + faster pulse when disconnected */
.dot-pulse.warn{background:var(--yellow); animation:pulseDotWarn 1.5s ease-out infinite;} /* yellow pulse for a "warning" connection state */
@keyframes pulseDot{0%{box-shadow:0 0 0 0 rgba(34,197,94,.55);}70%{box-shadow:0 0 0 7px rgba(34,197,94,0);}100%{box-shadow:0 0 0 0 rgba(34,197,94,0);}} /* green ring expanding outward and fading */
@keyframes pulseDotRed{0%{box-shadow:0 0 0 0 rgba(239,68,68,.6);}70%{box-shadow:0 0 0 7px rgba(239,68,68,0);}100%{box-shadow:0 0 0 0 rgba(239,68,68,0);}} /* same ring pulse, in red */
@keyframes pulseDotWarn{0%{box-shadow:0 0 0 0 rgba(234,179,8,.6);}70%{box-shadow:0 0 0 7px rgba(234,179,8,0);}100%{box-shadow:0 0 0 0 rgba(234,179,8,0);}} /* same ring pulse, in yellow */

.safety-bar{height:5px;border-radius:4px;margin-bottom:18px; /* the thin decorative diagonal-striped bar under the header */
  background:repeating-linear-gradient(135deg,var(--accent) 0 10px, #0c1222 10px 20px); /* repeating diagonal stripe pattern (hazard-tape look) */
  opacity:.85; box-shadow:0 2px 12px -2px rgba(79,124,255,.35);} /* slightly transparent, with a soft glow beneath it */

/* ---------- tab nav ---------- */
.tabs{display:flex; gap:6px; background:var(--card); border:1px solid var(--border); border-radius:14px; /* the pill-shaped bar holding the 5 tab buttons */
  padding:5px; margin-bottom:18px; backdrop-filter:blur(14px); overflow-x:auto;} /* scrolls horizontally if the tabs don't fit a narrow screen */
.tab-btn{flex:1; padding:11px 6px; border:none; border-radius:10px; background:transparent; color:var(--muted); /* each tab button shares the available width equally */
  font-weight:700; font-size:12px; cursor:pointer; font-family:inherit; transition:all .3s var(--ease); /* smooth transition for the active/hover state change */
  display:inline-flex; align-items:center; justify-content:center; gap:5px; white-space:nowrap;} /* icon+label centered, label never wraps to 2 lines */
.tab-btn.active{background:linear-gradient(135deg,var(--accent),var(--accent-2)); color:#fff; /* the currently-selected tab's gradient fill */
  box-shadow:0 6px 16px -6px rgba(79,124,255,.55);} /* glow shadow under the active tab */
.tab-btn:not(.active):hover{color:var(--text); background:rgba(255,255,255,.04);} /* subtle hover highlight on inactive tabs only */
.tabpage{display:none;} /* every tab's content panel starts hidden */
.tabpage.active{display:block;} /* only the currently-selected tab's panel is shown */

/* ---------- sensor / stat grid ---------- */
.grid{display:grid; grid-template-columns:repeat(auto-fit,minmax(132px,1fr)); gap:10px; margin-bottom:16px;} /* responsive grid of stat cards, auto-wrapping by available width */
.stat{background:var(--card); border:1px solid var(--border); border-radius:14px; padding:13px 12px; text-align:left; /* one small stat card (e.g. "Present Today") */
  backdrop-filter:blur(14px); transition:transform .3s var(--ease), border-color .3s; position:relative; overflow:hidden;} /* frosted glass + smooth hover lift; clips the top accent bar below */
.stat::before{content:""; position:absolute; inset:0 0 auto 0; height:3px; /* a thin colored accent bar across the stat card's top edge */
  background:linear-gradient(90deg,var(--accent),var(--accent-2)); opacity:.8;} /* default blue gradient accent */
.stat.ok::before{background:linear-gradient(90deg,var(--green),#4ade80);} /* green accent variant for a "good" stat */
.stat.bad::before{background:linear-gradient(90deg,var(--red),#f87171);} /* red accent variant for a "bad" stat */
.stat:hover{transform:translateY(-3px); border-color:var(--border-hi);} /* lifts slightly and highlights its border on hover */
.stat .label{color:var(--muted); font-size:11px; margin-bottom:7px; font-weight:600; display:flex; align-items:center; gap:6px;} /* the small label above the stat's number, with room for an icon */
.stat .value{font-size:20px; font-weight:800; font-variant-numeric:tabular-nums;} /* the big number itself; tabular-nums keeps digits aligned when it changes */
.stat .sub{font-size:11px; margin-top:3px; font-weight:700;} /* the small line under the number (e.g. a trend) */
.stat .sub.ok{color:var(--green);} .stat .sub.bad{color:var(--red);} .stat .sub.neutral{color:var(--muted);} /* color variants for that trend line */

/* ---------- cards ---------- */
.card{background:var(--card); border:1px solid var(--border); border-radius:18px; padding:16px; margin-bottom:16px; /* the generic rounded "panel" used throughout every tab */
  backdrop-filter:blur(14px); box-shadow:var(--shadow); transition:border-color .35s var(--ease);} /* frosted glass, drop shadow, smooth border-color transition */
.card:hover{border-color:var(--border-hi);} /* highlight a card's border on hover */
.card h2{font-size:13.5px; margin:0 0 13px; color:var(--text); font-weight:700; display:flex; align-items:center; gap:8px;} /* a card's section heading, with room for a badge icon */
.card h2 .badge{width:26px;height:26px;border-radius:9px; display:flex; align-items:center; justify-content:center; /* the small rounded-square icon badge beside a card's heading */
  background:linear-gradient(135deg,var(--accent),var(--accent-2)); color:#fff; flex-shrink:0; /* gradient fill, white icon, never shrinks */
  box-shadow:0 4px 12px -2px rgba(79,124,255,.5);} /* soft glow under the badge */
.card h2 small{margin-left:auto; font-weight:600; font-size:11px; color:var(--muted);} /* optional trailing note pushed to the right of the heading */

/* ---------- weekly bar chart ---------- */
.chart-wrap{display:flex; align-items:flex-end; gap:8px; height:120px; padding:8px 2px 0;} /* the Dashboard's 7-day bar-chart container; bars grow upward from the bottom */
.chart-col{flex:1; display:flex; flex-direction:column; align-items:center; gap:7px; height:100%; justify-content:flex-end;} /* one day's column: bar + labels, bottom-aligned */
.chart-col .bar{width:100%; max-width:30px; border-radius:7px 7px 3px 3px; background:linear-gradient(180deg,var(--accent-2),var(--accent)); /* the bar itself; rounded top corners only */
  height:3%; transition:height .8s var(--ease); box-shadow:0 4px 12px -4px rgba(79,124,255,.5); position:relative;} /* starts tiny and animates up to its real height via JS */
.chart-col .bar.today{background:linear-gradient(180deg,#4ade80,var(--green));} /* today's bar is colored green instead of blue, to stand out */
.chart-col .bar-label{font-size:10px; color:var(--muted); font-weight:700;} /* the day-of-week label under each bar */
.chart-col .bar-count{font-size:10.5px; color:var(--text); font-weight:800;} /* the scan-count number above/on each bar */

/* ---------- buttons ---------- */
.btns{display:flex; gap:8px; flex-wrap:wrap;} /* a row of buttons that share space and wrap if needed */
button{position:relative; overflow:hidden; flex:1; padding:14px 6px; border:1px solid var(--border); /* base button shape; overflow:hidden clips the ripple effect below */
  border-radius:12px; font-size:13.5px; font-weight:700; background:var(--card-2); color:var(--text); /* default neutral button look */
  cursor:pointer; user-select:none; -webkit-user-select:none; touch-action:manipulation; /* no text selection on tap/click; faster touch response */
  transition:transform .15s var(--ease), background .25s var(--ease), border-color .25s var(--ease), box-shadow .25s var(--ease); /* smooth hover/active transitions */
  font-family:inherit; display:inline-flex; align-items:center; justify-content:center; gap:7px; min-width:fit-content;} /* icon+label centered; never shrinks below its content */
button:hover{transform:translateY(-2px); border-color:var(--border-hi); box-shadow:0 8px 18px -8px rgba(79,124,255,.35);} /* lift + glow on hover */
button:active{transform:translateY(0) scale(.96); transition-duration:.05s;} /* quick "press down" shrink on click */
button:disabled{opacity:.4; cursor:not-allowed; transform:none!important;} /* visually faded and inert while disabled */
button.primary{background:linear-gradient(135deg,var(--accent),var(--accent-2)); color:#fff; border:none;} /* the main call-to-action style (blue gradient) */
button.primary:hover{box-shadow:0 10px 22px -8px rgba(79,124,255,.55);} /* stronger glow for primary buttons on hover */
button.success{background:linear-gradient(135deg,#17a34a,var(--green)); color:#fff; border:none;} /* green "confirm/accept" style */
button.danger{background:#2a1414; border-color:rgba(239,68,68,.35);} /* dark-red "destructive action" style */
button.danger:hover{border-color:rgba(239,68,68,.6); box-shadow:0 8px 18px -8px rgba(239,68,68,.4);} /* red glow on hover for danger buttons */
button.warn{background:#241d10;} /* dark-amber "caution" style (e.g. Block tab actions) */
button.warn:hover{border-color:rgba(234,179,8,.5); box-shadow:0 8px 18px -8px rgba(234,179,8,.35);} /* amber glow on hover for warn buttons */
button.ghost{background:transparent;} /* a borderless/transparent button variant */
button.sm{flex:none; padding:8px 12px; font-size:12px;} /* a smaller, non-growing button variant */
button.icon-only{flex:none; width:36px; height:36px; padding:0; border-radius:10px;} /* a square button that holds just one icon, no label */
.ripple{position:absolute; border-radius:50%; background:rgba(255,255,255,.45); transform:scale(0); /* the expanding-circle click-feedback effect, added by JS on click */
  animation:rippleAnim .55s ease-out; pointer-events:none;} /* animates outward once, then is removed */
@keyframes rippleAnim{to{transform:scale(2.6); opacity:0;}} /* the ripple grows and fades to nothing */

/* ---------- fields / forms ---------- */
.field{margin-bottom:14px;} /* spacing wrapper around one labeled form field */
.field label{display:block; color:var(--muted); font-size:11.5px; margin-bottom:5px; font-weight:600;} /* the field's label text, above the input */
.field input[type=number],.field input[type=text],.field input[type=tel],.field select{ /* shared styling for every text/number/tel input and select dropdown */
  width:100%; background:var(--card-2); border:1px solid var(--border); color:var(--text); /* full-width, dark input background */
  border-radius:10px; padding:11px; font-size:14px; font-weight:700; font-family:inherit; /* rounded corners, comfortable padding, bold readable text */
  transition:border-color .25s var(--ease), box-shadow .25s var(--ease); appearance:none;} /* smooth focus transition; removes the native OS select arrow styling */
.field input:focus,.field select:focus{outline:none; border-color:var(--accent); box-shadow:0 0 0 3px rgba(79,124,255,.2);} /* custom blue focus ring instead of the browser default outline */
.field .hint{font-size:11px; color:var(--muted-2); margin-top:5px; line-height:1.5;} /* small helper text under a field */
.two-col{display:grid; grid-template-columns:1fr 1fr; gap:12px;} /* lays two fields side by side (e.g. phone + group) */
.three-col{display:grid; grid-template-columns:1fr 1fr 1fr; gap:10px;} /* lays three fields side by side (e.g. minutes/hours/days) */

/* ---------- search box ---------- */
.search-box{position:relative; margin-bottom:14px;} /* wraps the search input so the icon can be absolutely positioned inside it */
.search-box .ic{position:absolute; left:13px; top:50%; transform:translateY(-50%); color:var(--muted); pointer-events:none;} /* the magnifying-glass icon sitting inside the input, left side */
.search-box input{width:100%; background:var(--card-2); border:1px solid var(--border); color:var(--text); /* the search input itself */
  border-radius:12px; padding:12px 14px 12px 38px; font-size:14px; font-weight:600; font-family:inherit; /* extra left padding makes room for the icon */
  transition:border-color .25s var(--ease), box-shadow .25s var(--ease);} /* smooth focus transition */
.search-box input:focus{outline:none; border-color:var(--accent); box-shadow:0 0 0 3px rgba(79,124,255,.2);} /* same custom focus ring as other inputs */

/* ---------- result list (search results) ---------- */
.result-list{display:flex; flex-direction:column; gap:8px;} /* stacks search-result rows vertically */
.result-item{display:flex; align-items:center; gap:11px; background:var(--card-2); border:1px solid var(--border); /* one clickable student row in a search result list */
  border-radius:13px; padding:11px 12px; cursor:pointer; transition:transform .25s var(--ease), border-color .25s var(--ease); text-align:left;} /* smooth hover slide, left-aligned text */
.result-item:hover{transform:translateX(3px); border-color:var(--border-hi);} /* nudges right and highlights border on hover */
.result-avatar{width:36px;height:36px;border-radius:50%; background:linear-gradient(135deg,var(--blue),var(--blue-2)); /* the round initials-avatar in a result row */
  display:flex; align-items:center; justify-content:center; color:#fff; font-weight:800; font-size:13px; flex-shrink:0;} /* centers the initials text, never shrinks */
.result-info{flex:1; min-width:0;} /* the name+meta text block; min-width:0 lets its text actually truncate */
.result-name{font-weight:700; font-size:13.5px; overflow:hidden; text-overflow:ellipsis; white-space:nowrap;} /* the student's name, truncated with "..." if too long */
.result-meta{font-size:11px; color:var(--muted); overflow:hidden; text-overflow:ellipsis; white-space:nowrap;} /* the secondary line (e.g. group/phone), also truncated */
.result-tags{display:flex; gap:5px; flex-shrink:0;} /* holds the status pill(s) at the right edge of a result row */

/* ---------- status pills / badges ---------- */
.pill{display:inline-flex; align-items:center; gap:5px; font-size:10.5px; font-weight:700; padding:4px 9px; border-radius:999px; white-space:nowrap;} /* a small rounded status capsule (present/absent/blocked) */
.pill.present{background:rgba(34,197,94,.15); color:#4ade80;} /* green "checked in" pill */
.pill.absent{background:rgba(140,150,172,.15); color:var(--muted);} /* neutral gray "checked out" pill */
.pill.blocked{background:rgba(239,68,68,.15); color:#f87171;} /* red "currently blocked" pill */
.pill.ok{background:rgba(34,197,94,.15); color:#4ade80;} /* generic green "ok" pill (e.g. not blocked) */

.result-badge{display:inline-flex; align-items:center; gap:5px; font-size:11px; font-weight:700; padding:5px 10px; border-radius:999px; white-space:nowrap;} /* a slightly larger pill used for log-entry results */
.result-badge.accepted{background:rgba(34,197,94,.14); color:#4ade80;} /* green "scan accepted" badge */
.result-badge.rejected_unknown{background:rgba(234,179,8,.14); color:#facc15;} /* yellow "unknown card" badge */
.result-badge.rejected_blocked{background:rgba(239,68,68,.16); color:#f87171;} /* red "blocked student" badge */

/* ---------- profile card (Block / Individual) ---------- */
.profile-card{background:var(--card-2); border:1px solid var(--border); border-radius:16px; padding:16px; margin-bottom:14px;} /* the box showing one selected student's details */
.profile-head{display:flex; align-items:center; gap:12px; margin-bottom:12px;} /* avatar + name/sub row at the top of a profile card */
.profile-avatar{width:50px;height:50px;border-radius:50%; background:linear-gradient(135deg,var(--blue),var(--blue-2)); /* the larger round initials-avatar on a profile card */
  display:flex; align-items:center; justify-content:center; color:#fff; font-weight:800; font-size:17px; flex-shrink:0;} /* centers the initials, never shrinks */
.profile-name{font-weight:800; font-size:15.5px;} /* the student's full name on their profile card */
.profile-sub{font-size:11.5px; color:var(--muted); margin-top:2px;} /* the line under the name (e.g. group + UID) */
.profile-grid{display:grid; grid-template-columns:1fr 1fr; gap:10px; margin-bottom:4px;} /* 2-column grid of the small detail fields (phone, UID, etc.) */
.profile-field{background:var(--card-solid); border-radius:10px; padding:9px 11px;} /* one key/value box inside the profile grid */
.profile-field .k{font-size:10px; color:var(--muted); text-transform:uppercase; letter-spacing:.4px; margin-bottom:3px; font-weight:700;} /* the field's small uppercase label */
.profile-field .v{font-size:13px; font-weight:700; font-family:ui-monospace,Consolas,monospace; word-break:break-all;} /* the field's value, monospaced so UIDs line up and wrap safely */

.countdown{text-align:center; padding:14px; background:rgba(239,68,68,.1); border:1px solid rgba(239,68,68,.3); /* the "time remaining on block" box on the Block tab */
  border-radius:12px; margin-bottom:12px;} /* rounded red-tinted panel */
.countdown .k{font-size:11px; color:#f87171; font-weight:700; text-transform:uppercase; letter-spacing:.4px; margin-bottom:6px;} /* the small "BLOCKED FOR" label */
.countdown .v{font-size:22px; font-weight:800; font-variant-numeric:tabular-nums; color:#fff;} /* the big live-updating remaining-time number */

/* ---------- add-student wizard ---------- */
.wizard-box{background:var(--card-2); border:1px dashed var(--border); border-radius:14px; padding:20px; text-align:center;} /* the Settings tab's "Scan New Card" box, idle state (dashed border) */
.wizard-box.waiting{border-color:var(--accent); background:rgba(79,124,255,.08);} /* blue tint while actively waiting for a card tap */
.wizard-box.captured{border-color:var(--green); background:rgba(34,197,94,.08); text-align:left;} /* green tint once a card has been captured, switches to left-aligned form layout */
.pulse-ring{width:56px;height:56px;border-radius:50%; margin:0 auto 12px; position:relative; /* the circular icon with expanding rings shown while waiting for a tap */
  display:flex; align-items:center; justify-content:center; background:rgba(79,124,255,.15); color:var(--accent);} /* centers its icon, tinted blue */
.pulse-ring::before,.pulse-ring::after{content:""; position:absolute; inset:0; border-radius:50%; border:2px solid var(--accent); /* the two expanding ring outlines (pseudo-elements, so no extra markup needed) */
  animation:pulseRing 1.8s ease-out infinite;} /* each ring expands and fades out, looping */
.pulse-ring::after{animation-delay:.6s;} /* offsets the second ring so they don't pulse in sync */
@keyframes pulseRing{0%{transform:scale(.8); opacity:.9;}100%{transform:scale(1.9); opacity:0;}} /* a ring growing from small/visible to large/invisible */
.wizard-box h3{margin:0 0 4px; font-size:14.5px;} /* the wizard box's heading text (e.g. "Waiting for card...") */
.wizard-box p{margin:0; font-size:12px; color:var(--muted);} /* the wizard box's helper/instruction text */
.captured-uid{font-family:ui-monospace,Consolas,monospace; font-weight:800; font-size:16px; letter-spacing:1px; /* the captured card's UID, shown in monospace once scanned */
  background:var(--card-solid); padding:8px 12px; border-radius:9px; display:inline-block; margin:6px 0 10px; color:var(--green);} /* pill-like background behind the UID text */
.warn-box{background:rgba(234,179,8,.12); border:1px solid rgba(234,179,8,.35); border-radius:10px; padding:10px 12px; /* a small amber warning banner (e.g. "this UID is already registered") */
  font-size:12px; color:#facc15; margin-bottom:10px; display:flex; gap:8px; align-items:flex-start;} /* room for a warning icon beside the text */

/* ---------- logs / history table ---------- */
.log-table{width:100%; border-collapse:collapse; font-size:12.5px;} /* the scan-history table on the Dashboard/Logs tabs */
.log-table th{text-align:left; color:var(--muted); font-weight:700; font-size:10px; text-transform:uppercase; /* column headers: small, muted, uppercase */
  letter-spacing:.4px; padding:7px 6px; border-bottom:1px solid var(--border); position:sticky; top:0; background:var(--card);} /* header row sticks to the top while the table scrolls */
.log-table td{padding:9px 6px; border-bottom:1px solid var(--border); vertical-align:middle;} /* a normal data cell, with a thin divider line below it */
.log-table tr:last-child td{border-bottom:none;} /* no divider line under the very last row */
.log-table .t-time{color:var(--muted); font-size:11px; white-space:nowrap;} /* the timestamp column: muted, never wraps */
.log-table .t-name{font-weight:700;} /* the student-name column: bold */
.log-table .t-name.unknown{color:var(--muted); font-style:italic; font-weight:600;} /* "Unknown card" rows are shown muted + italic instead of bold */
.table-scroll{overflow-x:auto; margin:0 -2px;} /* lets a wide table scroll horizontally on narrow screens */
.empty-state{text-align:center; padding:30px 10px; color:var(--muted);} /* the "no records yet" placeholder shown instead of an empty table */
.empty-state .ic{width:36px;height:36px; margin-bottom:10px; opacity:.5;} /* the faded icon above the empty-state message */

/* ---------- toast ---------- */
.toast{position:fixed; bottom:18px; left:50%; transform:translateX(-50%) translateY(20px); opacity:0; /* the temporary pop-up notification, fixed near the bottom, centered, starts hidden/offset */
  background:rgba(22,30,48,.94); backdrop-filter:blur(16px); color:#fff; padding:13px 20px; border-radius:14px; /* dark frosted pill shape */
  font-size:13.5px; z-index:120; border:1px solid var(--border-hi); box-shadow:0 12px 30px -8px rgba(0,0,0,.6); /* sits above other UI, with a glowing border and shadow */
  transition:opacity .35s var(--ease), transform .35s var(--ease); display:flex; align-items:center; gap:8px; max-width:88vw;} /* smooth slide/fade in-out; room for an icon beside the message */
.toast.show{opacity:1; transform:translateX(-50%) translateY(0);} /* the visible/shown state, slid up into place */
.toast.success{border-color:rgba(34,197,94,.6);} /* green-bordered variant for success messages */
.toast.warning{border-color:rgba(234,179,8,.6);} /* amber-bordered variant for warning messages */
.toast.danger{border-color:rgba(239,68,68,.6);} /* red-bordered variant for error messages */

/* ---------- modal ---------- */
.modal-overlay{position:fixed; inset:0; background:rgba(5,7,12,.72); backdrop-filter:blur(6px); z-index:200; /* full-screen dark backdrop behind a modal dialog */
  display:none; align-items:center; justify-content:center; padding:20px; opacity:0; transition:opacity .3s var(--ease);} /* hidden by default; centers its modal box when shown */
.modal-overlay.show{display:flex; opacity:1;} /* the visible/open state of a modal */
.modal-box{background:var(--card-solid); border:1px solid var(--border-hi); border-radius:20px; padding:22px; /* the modal dialog's own panel */
  max-width:420px; width:100%; max-height:86vh; overflow-y:auto; box-shadow:0 24px 60px -12px rgba(0,0,0,.7); /* capped size, scrolls internally if its content is tall */
  transform:scale(.92) translateY(14px); transition:transform .35s var(--ease); position:relative;} /* starts slightly shrunk/offset for a "pop in" animation */
.modal-overlay.show .modal-box{transform:scale(1) translateY(0);} /* scales up to full size once the modal is shown */
.modal-box h3{margin:0 0 4px; font-size:16px; font-weight:800; display:flex; align-items:center; gap:9px;} /* the modal's title row, with room for an icon */
.modal-box p{font-size:13px; color:var(--muted); line-height:1.6;} /* the modal's body/explanation text */
.modal-close{position:absolute; top:16px; right:16px; width:30px; height:30px; border-radius:50%; border:none; /* the round "X" close button, top-right corner */
  background:var(--card-2); color:var(--muted); display:flex; align-items:center; justify-content:center; cursor:pointer; flex:none; padding:0;} /* centers the X icon inside the circle */
.modal-close:hover{color:var(--text); border-color:var(--border-hi); transform:none;} /* brightens on hover; explicitly cancels the generic button hover-lift */

/* ---------- network info / spec rows ---------- */
.spec-row{display:flex; justify-content:space-between; padding:9px 0; border-bottom:1px dashed var(--border); font-size:13px;} /* one label/value row (e.g. in a network-info modal) */
.spec-row:last-child{border-bottom:none;} /* no divider under the last row */
.spec-row .k{color:var(--muted);} /* the row's label (left side), muted */
.spec-row .v{font-weight:700; font-family:ui-monospace,Consolas,monospace;} /* the row's value (right side), bold monospace */

footer{text-align:center; color:var(--muted-2); font-size:11px; margin-top:20px; letter-spacing:.3px;} /* the page footer ("Astro Point 2026"): small, centered, dim */

/* ---------- RTL / small screens ---------- */
@media (max-width:420px){ /* on very narrow phone screens */
  .two-col,.three-col{grid-template-columns:1fr;} /* collapse 2/3-column field layouts down to a single column */
  .profile-grid{grid-template-columns:1fr;} /* collapse the profile detail grid down to a single column too */
}
</style>
</head>
<body>

<!-- invisible SVG "icon sprite sheet": every icon used on the page is defined once here as a <symbol>,
     then drawn elsewhere via <svg class="ic"><use href="#ic-NAME"></use></svg> -->
<svg style="position:absolute;width:0;height:0;overflow:hidden" aria-hidden="true" focusable="false"> <!-- zero-size and hidden from screen readers: this block only *defines* icons, it draws nothing itself -->
<defs> <!-- SVG's "definitions" container; nothing inside <defs> renders on its own -->
<symbol id="ic-grid" viewBox="0 0 24 24"><rect x="3" y="3" width="7" height="7"></rect><rect x="14" y="3" width="7" height="7"></rect><rect x="14" y="14" width="7" height="7"></rect><rect x="3" y="14" width="7" height="7"></rect></symbol> <!-- "grid" icon: Dashboard tab -->
<symbol id="ic-sliders" viewBox="0 0 24 24"><line x1="4" y1="21" x2="4" y2="14"></line><line x1="4" y1="10" x2="4" y2="3"></line><line x1="12" y1="21" x2="12" y2="12"></line><line x1="12" y1="8" x2="12" y2="3"></line><line x1="20" y1="21" x2="20" y2="16"></line><line x1="20" y1="12" x2="20" y2="3"></line><line x1="1" y1="14" x2="7" y2="14"></line><line x1="9" y1="8" x2="15" y2="8"></line><line x1="17" y1="16" x2="23" y2="16"></line></symbol> <!-- "sliders" icon: Settings tab -->
<symbol id="ic-ban" viewBox="0 0 24 24"><circle cx="12" cy="12" r="9"></circle><line x1="5.5" y1="5.5" x2="18.5" y2="18.5"></line></symbol> <!-- "no-entry/ban" icon: Block tab -->
<symbol id="ic-list" viewBox="0 0 24 24"><line x1="8" y1="6" x2="21" y2="6"></line><line x1="8" y1="12" x2="21" y2="12"></line><line x1="8" y1="18" x2="21" y2="18"></line><line x1="3" y1="6" x2="3.01" y2="6"></line><line x1="3" y1="12" x2="3.01" y2="12"></line><line x1="3" y1="18" x2="3.01" y2="18"></line></symbol> <!-- "list" icon: Logs tab -->
<symbol id="ic-search" viewBox="0 0 24 24"><circle cx="11" cy="11" r="8"></circle><line x1="21" y1="21" x2="16.65" y2="16.65"></line></symbol> <!-- "magnifying glass" icon: Individual tab, search boxes -->
<symbol id="ic-users" viewBox="0 0 24 24"><path d="M17 21v-2a4 4 0 0 0-4-4H5a4 4 0 0 0-4 4v2"></path><circle cx="9" cy="7" r="4"></circle><path d="M23 21v-2a4 4 0 0 0-3-3.87"></path><path d="M16 3.13a4 4 0 0 1 0 7.75"></path></symbol> <!-- "multiple people" icon: Total Students stat -->
<symbol id="ic-user" viewBox="0 0 24 24"><path d="M20 21v-2a4 4 0 0 0-4-4H8a4 4 0 0 0-4 4v2"></path><circle cx="12" cy="7" r="4"></circle></symbol> <!-- "single person" icon: Present Now stat, profile cards -->
<symbol id="ic-user-plus" viewBox="0 0 24 24"><path d="M16 21v-2a4 4 0 0 0-4-4H5a4 4 0 0 0-4 4v2"></path><circle cx="8.5" cy="7" r="4"></circle><line x1="20" y1="8" x2="20" y2="14"></line><line x1="17" y1="11" x2="23" y2="11"></line></symbol> <!-- "person with +" icon: Add Student -->
<symbol id="ic-check-circle" viewBox="0 0 24 24"><circle cx="12" cy="12" r="9"></circle><path d="M8 12.5l2.7 2.7L16 9.2"></path></symbol> <!-- "checkmark circle" icon: accepted scans -->
<symbol id="ic-x-circle" viewBox="0 0 24 24"><circle cx="12" cy="12" r="9"></circle><line x1="9" y1="9" x2="15" y2="15"></line><line x1="15" y1="9" x2="9" y2="15"></line></symbol> <!-- "X circle" icon: rejected scans -->
<symbol id="ic-activity" viewBox="0 0 24 24"><polyline points="22 12 18 12 15 21 9 3 6 12 2 12"></polyline></symbol> <!-- "heartbeat/pulse" icon: scan activity -->
<symbol id="ic-clock" viewBox="0 0 24 24"><circle cx="12" cy="12" r="9"></circle><polyline points="12 7 12 12 16 14"></polyline></symbol> <!-- "clock" icon: recent activity / timestamps -->
<symbol id="ic-wifi" viewBox="0 0 24 24"><path d="M5 12.55a11 11 0 0 1 14.08 0"></path><path d="M1.42 9a16 16 0 0 1 21.16 0"></path><path d="M8.53 16.11a6 6 0 0 1 6.95 0"></path><line x1="12" y1="20" x2="12.01" y2="20"></line></symbol> <!-- "Wi-Fi" icon: Network & Device card -->
<symbol id="ic-cpu" viewBox="0 0 24 24"><rect x="4" y="4" width="16" height="16" rx="2"></rect><rect x="9" y="9" width="6" height="6"></rect><line x1="9" y1="1" x2="9" y2="4"></line><line x1="15" y1="1" x2="15" y2="4"></line><line x1="9" y1="20" x2="9" y2="23"></line><line x1="15" y1="20" x2="15" y2="23"></line><line x1="20" y1="9" x2="23" y2="9"></line><line x1="20" y1="14" x2="23" y2="14"></line><line x1="1" y1="9" x2="4" y2="9"></line><line x1="1" y1="14" x2="4" y2="14"></line></symbol> <!-- "CPU/chip" icon: device info (defined, available if needed) -->
<symbol id="ic-save" viewBox="0 0 24 24"><path d="M19 21H5a2 2 0 0 1-2-2V5a2 2 0 0 1 2-2h11l5 5v11a2 2 0 0 1-2 2z"></path><polyline points="17 21 17 13 7 13 7 21"></polyline><polyline points="7 3 7 8 15 8"></polyline></symbol> <!-- "floppy disk/save" icon: Save Student button -->
<symbol id="ic-trash" viewBox="0 0 24 24"><polyline points="3 6 5 6 21 6"></polyline><path d="M19 6l-1.5 14.5a2 2 0 0 1-2 1.8H8.5a2 2 0 0 1-2-1.8L5 6"></path><path d="M10 11v6"></path><path d="M14 11v6"></path><path d="M9 6V4a1 1 0 0 1 1-1h4a1 1 0 0 1 1 1v2"></path></symbol> <!-- "trash can" icon: Clear All Logs button -->
<symbol id="ic-x" viewBox="0 0 24 24"><line x1="18" y1="6" x2="6" y2="18"></line><line x1="6" y1="6" x2="18" y2="18"></line></symbol> <!-- "X" icon: Cancel buttons, modal close -->
<symbol id="ic-shield" viewBox="0 0 24 24"><path d="M12 22s8-4 8-10V5l-8-3-8 3v7c0 6 8 10 8 10z"></path></symbol> <!-- "shield" icon: block/safety related UI (defined, available if needed) -->
<symbol id="ic-alert-triangle" viewBox="0 0 24 24"><path d="M10.29 3.86L1.82 18a2 2 0 0 0 1.71 3h16.94a2 2 0 0 0 1.71-3L13.71 3.86a2 2 0 0 0-3.42 0z"></path><line x1="12" y1="9" x2="12" y2="13"></line><line x1="12" y1="17" x2="12.01" y2="17"></line></symbol> <!-- "warning triangle" icon: warn-box messages -->
<symbol id="ic-arrow-left" viewBox="0 0 24 24"><line x1="19" y1="12" x2="5" y2="12"></line><polyline points="12 19 5 12 12 5"></polyline></symbol> <!-- "back arrow" icon: navigating back within a tab (defined, available if needed) -->
<symbol id="ic-refresh" viewBox="0 0 24 24"><polyline points="23 4 23 10 17 10"></polyline><polyline points="1 20 1 14 7 14"></polyline><path d="M3.51 9a9 9 0 0 1 14.85-3.36L23 10M1 14l4.64 4.36A9 9 0 0 0 20.49 15"></path></symbol> <!-- "refresh/reload" icon (defined, available if needed) -->
<symbol id="ic-id-card" viewBox="0 0 24 24"><rect x="2" y="5" width="20" height="14" rx="2"></rect><circle cx="8" cy="12" r="2.2"></circle><line x1="13.5" y1="9.5" x2="19" y2="9.5"></line><line x1="13.5" y1="13" x2="19" y2="13"></line></symbol> <!-- "ID card" icon: Scan New Card / Check-in-Check-out stat -->
<symbol id="ic-phone" viewBox="0 0 24 24"><path d="M22 16.92v3a2 2 0 0 1-2.18 2 19.79 19.79 0 0 1-8.63-3.07 19.5 19.5 0 0 1-6-6 19.79 19.79 0 0 1-3.07-8.67A2 2 0 0 1 4.11 2h3a2 2 0 0 1 2 1.72c.127.96.361 1.903.7 2.81a2 2 0 0 1-.45 2.11L8.09 9.91a16 16 0 0 0 6 6l1.27-1.27a2 2 0 0 1 2.11-.45c.907.339 1.85.573 2.81.7A2 2 0 0 1 22 16.92z"></path></symbol> <!-- "phone" icon: mobile number field (defined, available if needed) -->
<symbol id="ic-database" viewBox="0 0 24 24"><ellipse cx="12" cy="5" rx="9" ry="3"></ellipse><path d="M21 5v6c0 1.66-4 3-9 3s-9-1.34-9-3V5"></path><path d="M21 11v6c0 1.66-4 3-9 3s-9-1.34-9-3v-6"></path></symbol> <!-- "database/stack" icon: Data & Storage card -->
</defs> <!-- end of icon definitions -->
</svg> <!-- end of the icon sprite sheet -->

<!-- the three large blurred, slowly-drifting colored circles that give the page its ambient glow -->
<div class="bg-blob b1"></div> <!-- blue blob, top-right -->
<div class="bg-blob b2"></div> <!-- purple-blue blob, bottom-left -->
<div class="bg-blob b3"></div> <!-- faint green blob, center -->

<div class="wrap"> <!-- the centered, width-capped content column that holds the whole dashboard -->

  <header class="reveal d1">
    <div class="brand">
      <div class="badge-icon">
        <div class="card"></div>
        <div class="line l1"></div>
        <div class="line l2"></div>
        <div class="line l3"></div>
        <div class="photo"></div>
        <div class="scan"></div>
      </div>
      <h1><span class="en">Smart Attendance</span><span class="sub">University System</span></h1>
    </div>
    <div class="status-pill"><span id="connDot" class="dot-pulse warn"></span><span id="connText">Connecting&hellip;</span></div>
  </header>

  <div class="safety-bar reveal d1"></div>

  <nav class="tabs reveal d1">
    <button class="tab-btn active" data-tab="dash" onclick="showTab('dash')"><svg class="ic"><use href="#ic-grid"></use></svg>Dashboard</button>
    <button class="tab-btn" data-tab="settings" onclick="showTab('settings')"><svg class="ic"><use href="#ic-sliders"></use></svg>Settings</button>
    <button class="tab-btn" data-tab="block" onclick="showTab('block')"><svg class="ic"><use href="#ic-ban"></use></svg>Block</button>
    <button class="tab-btn" data-tab="logs" onclick="showTab('logs')"><svg class="ic"><use href="#ic-list"></use></svg>Logs</button>
    <button class="tab-btn" data-tab="individual" onclick="showTab('individual')"><svg class="ic"><use href="#ic-search"></use></svg>Individual</button>
  </nav>

  <!-- ============================= DASHBOARD TAB ============================= -->
  <div id="tabDash" class="tabpage active">

    <div class="grid reveal d2">
      <div class="stat" id="statTotal"><div class="label"><svg class="ic"><use href="#ic-users"></use></svg>Total Students</div><div class="value">&ndash;&ndash;</div></div>
      <div class="stat ok" id="statPresent"><div class="label"><svg class="ic"><use href="#ic-user"></use></svg>Present Now</div><div class="value">&ndash;&ndash;</div></div>
      <div class="stat" id="statScansToday"><div class="label"><svg class="ic"><use href="#ic-activity"></use></svg>Scans Today</div><div class="value">&ndash;&ndash;</div></div>
      <div class="stat ok" id="statAccepted"><div class="label"><svg class="ic"><use href="#ic-check-circle"></use></svg>Accepted Today</div><div class="value">&ndash;&ndash;</div></div>
      <div class="stat bad" id="statRejected"><div class="label"><svg class="ic"><use href="#ic-x-circle"></use></svg>Rejected Today</div><div class="value">&ndash;&ndash;</div></div>
      <div class="stat" id="statCheckInOut"><div class="label"><svg class="ic"><use href="#ic-id-card"></use></svg>Check-in / Check-out</div><div class="value">&ndash;&ndash;</div></div>
    </div>

    <div class="card reveal d3">
      <h2><span class="badge"><svg class="ic"><use href="#ic-activity"></use></svg></span>Attendance &mdash; Last 7 Days<small id="chartHint">accepted scans</small></h2>
      <div class="chart-wrap" id="weeklyChart"></div>
    </div>

    <div class="card reveal d4">
      <h2><span class="badge"><svg class="ic"><use href="#ic-clock"></use></svg></span>Recent Activity<small>last 10 scans</small></h2>
      <div class="table-scroll">
        <table class="log-table">
          <tr><th>Time</th><th>Student</th><th>Action</th><th>Result</th></tr>
          <tbody id="recentBody"></tbody>
        </table>
      </div>
      <div class="empty-state" id="recentEmpty" style="display:none;">
        <svg class="ic ic-lg"><use href="#ic-activity"></use></svg><div>No scans yet</div>
      </div>
    </div>

  </div>

  <!-- ============================= SETTINGS TAB ============================= -->
  <div id="tabSettings" class="tabpage">

    <div class="card reveal d2">
      <h2><span class="badge"><svg class="ic"><use href="#ic-user-plus"></use></svg></span>Add Student</h2>

      <div id="wizardIdle">
        <p class="field hint" style="margin-top:-6px;">Press the button, then hold the student's card against the reader. Their card ID is captured automatically &mdash; you just fill in their details afterwards.</p>
        <div class="btns"><button class="primary" onclick="startScanCard()"><svg class="ic ic-sm"><use href="#ic-id-card"></use></svg>Scan New Card</button></div>
      </div>

      <div id="wizardWaiting" class="wizard-box waiting" style="display:none;">
        <div class="pulse-ring"><svg class="ic ic-lg"><use href="#ic-id-card"></use></svg></div>
        <h3>Waiting for card&hellip;</h3>
        <p>Hold the student's card against the RFID reader now.</p>
        <div class="btns" style="margin-top:14px;"><button class="ghost sm" onclick="cancelScanCard()"><svg class="ic ic-sm"><use href="#ic-x"></use></svg>Cancel</button></div>
      </div>

      <div id="wizardCaptured" class="wizard-box captured" style="display:none;">
        <div id="capturedWarning"></div>
        <div style="text-align:center;">
          <div class="field hint" style="margin:0;">Card ID captured</div>
          <div class="captured-uid" id="capturedUidText">&ndash;&ndash;</div>
        </div>
        <div class="field"><label>Full Name</label><input type="text" id="newStudName" placeholder="e.g. Ahmed Samir"></div>
        <div class="two-col">
          <div class="field"><label>Mobile Number</label><input type="tel" id="newStudPhone" placeholder="01xxxxxxxxx"></div>
          <div class="field"><label>Academic Group</label><input type="text" id="newStudGroup" placeholder="e.g. CS &ndash; Year 3"></div>
        </div>
        <div class="btns">
          <button class="primary" onclick="submitNewStudent()"><svg class="ic ic-sm"><use href="#ic-save"></use></svg>Save Student</button>
          <button class="ghost sm" onclick="cancelScanCard()"><svg class="ic ic-sm"><use href="#ic-x"></use></svg>Cancel</button>
        </div>
      </div>
    </div>

    <div class="card reveal d3">
      <h2><span class="badge"><svg class="ic"><use href="#ic-database"></use></svg></span>Data &amp; Storage</h2>
      <div class="spec-row"><span class="k">Stored scan history</span><span class="v" id="logsCountInfo">&ndash;&ndash;</span></div>
      <div class="spec-row"><span class="k">Retention window</span><span class="v">30 days (auto-trimmed)</span></div>
      <div class="field hint">Logs older than 30 days are trimmed automatically. Use this only to wipe everything immediately &mdash; it cannot be undone.</div>
      <div class="btns"><button class="danger" onclick="confirmClearLogs()"><svg class="ic ic-sm"><use href="#ic-trash"></use></svg>Clear All Logs</button></div>
    </div>

    <div class="card reveal d4">
      <h2><span class="badge"><svg class="ic"><use href="#ic-wifi"></use></svg></span>Network &amp; Device</h2>
      <div class="spec-row"><span class="k">Network name (SSID)</span><span class="v" id="netSsid">&ndash;&ndash;</span></div>
      <div class="spec-row"><span class="k">Password</span><span class="v">Astro123</span></div>
      <div class="spec-row"><span class="k">Dashboard address</span><span class="v" id="netIp">&ndash;&ndash;</span></div>
      <div class="spec-row"><span class="k">Device uptime</span><span class="v" id="netUptime">&ndash;&ndash;</span></div>
      <div class="spec-row"><span class="k">Clock status</span><span class="v" id="netClock">&ndash;&ndash;</span></div>
    </div>

  </div>

  <!-- ============================= BLOCK TAB ============================= -->
  <div id="tabBlock" class="tabpage">
    <div class="card reveal d2">
      <h2><span class="badge"><svg class="ic"><use href="#ic-ban"></use></svg></span>Block / Unblock a Student</h2>
      <div class="search-box"><svg class="ic"><use href="#ic-search"></use></svg><input type="text" id="blockSearchInput" placeholder="Search by name or card ID&hellip;" oninput="onBlockSearchInput()"></div>
      <div class="result-list" id="blockResults"></div>
      <div class="empty-state" id="blockEmpty"><svg class="ic ic-lg"><use href="#ic-search"></use></svg><div>Start typing a student's name or ID to find them</div></div>
    </div>

    <div class="card reveal d3" id="blockProfileCard" style="display:none;">
      <h2><span class="badge"><svg class="ic"><use href="#ic-user"></use></svg></span>Selected Student</h2>
      <div class="profile-card">
        <div class="profile-head">
          <div class="profile-avatar" id="blockAvatar">?</div>
          <div><div class="profile-name" id="blockName">&ndash;&ndash;</div><div class="profile-sub" id="blockGroup">&ndash;&ndash;</div></div>
        </div>
        <div class="profile-grid">
          <div class="profile-field"><div class="k">Card ID</div><div class="v" id="blockUid">&ndash;&ndash;</div></div>
          <div class="profile-field"><div class="k">Status</div><div class="v" id="blockStatusText">&ndash;&ndash;</div></div>
        </div>
      </div>

      <div id="blockActiveBox" style="display:none;">
        <div class="countdown"><div class="k">Blocked &mdash; time remaining</div><div class="v" id="blockCountdown">&ndash;&ndash;</div></div>
        <div class="btns"><button class="success" onclick="submitUnblock()"><svg class="ic ic-sm"><use href="#ic-check-circle"></use></svg>Unblock Now</button></div>
      </div>

      <div id="blockFormBox">
        <div class="field hint" style="margin-top:0;">Block this student from checking in/out until the duration below passes.</div>
        <div class="three-col">
          <div class="field"><label>Minutes</label><input type="number" min="0" id="blockMinutes" value="0"></div>
          <div class="field"><label>Hours</label><input type="number" min="0" id="blockHours" value="0"></div>
          <div class="field"><label>Days</label><input type="number" min="0" id="blockDays" value="0"></div>
        </div>
        <div class="btns"><button class="danger" onclick="submitBlock()"><svg class="ic ic-sm"><use href="#ic-ban"></use></svg>Block Student</button></div>
      </div>
    </div>
  </div>

  <!-- ============================= LOGS / HISTORY TAB ============================= -->
  <div id="tabLogs" class="tabpage">
    <div class="card reveal d2">
      <h2><span class="badge"><svg class="ic"><use href="#ic-list"></use></svg></span>Attendance History<small>last 30 days</small></h2>
      <div class="search-box"><svg class="ic"><use href="#ic-search"></use></svg><input type="text" id="logsSearchInput" placeholder="Search by name or card ID&hellip;" oninput="onLogsFilterChanged()"></div>
      <div class="field">
        <select id="logsResultFilter" onchange="onLogsFilterChanged()">
          <option value="">All results</option>
          <option value="accepted">Accepted only</option>
          <option value="rejected_unknown">Rejected &ndash; unknown card</option>
          <option value="rejected_blocked">Rejected &ndash; blocked</option>
        </select>
      </div>
      <div class="table-scroll">
        <table class="log-table">
          <tr><th>Time</th><th>Student</th><th>Group</th><th>Action</th><th>Result</th></tr>
          <tbody id="logsBody"></tbody>
        </table>
      </div>
      <div class="empty-state" id="logsEmpty" style="display:none;"><svg class="ic ic-lg"><use href="#ic-list"></use></svg><div>No matching records</div></div>
      <div class="btns" style="margin-top:12px;">
        <button class="ghost sm" id="btnLoadMoreLogs" onclick="loadMoreLogs()" style="display:none;"><svg class="ic ic-sm"><use href="#ic-refresh"></use></svg>Load More</button>
      </div>
      <div class="field hint" id="logsTotalInfo" style="text-align:center;"></div>
    </div>
  </div>

  <!-- ============================= INDIVIDUAL TAB ============================= -->
  <div id="tabIndividual" class="tabpage">
    <div class="card reveal d2" id="indivSearchCard">
      <h2><span class="badge"><svg class="ic"><use href="#ic-search"></use></svg></span>Find a Student</h2>
      <div class="search-box"><svg class="ic"><use href="#ic-search"></use></svg><input type="text" id="indivSearchInput" placeholder="Search by name or card ID&hellip;" oninput="onIndivSearchInput()"></div>
      <div class="result-list" id="indivResults"></div>
      <div class="empty-state" id="indivEmpty"><svg class="ic ic-lg"><use href="#ic-search"></use></svg><div>Start typing a student's name or ID to open their full record</div></div>
    </div>

    <div id="indivProfileWrap" style="display:none;">
      <button class="ghost sm" style="margin-bottom:12px;" onclick="backToIndividualSearch()"><svg class="ic ic-sm"><use href="#ic-arrow-left"></use></svg>Back to search</button>

      <div class="card reveal d2">
        <div class="profile-card" style="margin-bottom:0;">
          <div class="profile-head">
            <div class="profile-avatar" id="indivAvatar">?</div>
            <div style="flex:1;"><div class="profile-name" id="indivName">&ndash;&ndash;</div><div class="profile-sub" id="indivGroup">&ndash;&ndash;</div></div>
            <button class="icon-only danger" title="Remove student" onclick="confirmDeleteStudent()"><svg class="ic ic-sm"><use href="#ic-trash"></use></svg></button>
          </div>
          <div class="profile-grid">
            <div class="profile-field"><div class="k">Card ID</div><div class="v" id="indivUid">&ndash;&ndash;</div></div>
            <div class="profile-field"><div class="k">Mobile</div><div class="v" id="indivPhone">&ndash;&ndash;</div></div>
            <div class="profile-field"><div class="k">Current Status</div><div class="v" id="indivPresent">&ndash;&ndash;</div></div>
            <div class="profile-field"><div class="k">Block Status</div><div class="v" id="indivBlocked">&ndash;&ndash;</div></div>
          </div>
        </div>
      </div>

      <div class="card reveal d3">
        <h2><span class="badge"><svg class="ic"><use href="#ic-clock"></use></svg></span>Full History</h2>
        <div class="table-scroll">
          <table class="log-table">
            <tr><th>Time</th><th>Action</th><th>Result</th></tr>
            <tbody id="indivHistoryBody"></tbody>
          </table>
        </div>
        <div class="empty-state" id="indivHistoryEmpty" style="display:none;"><svg class="ic ic-lg"><use href="#ic-clock"></use></svg><div>No recorded scans yet</div></div>
        <div class="btns" style="margin-top:12px;">
          <button class="ghost sm" id="btnLoadMoreIndiv" onclick="loadMoreIndivHistory()" style="display:none;"><svg class="ic ic-sm"><use href="#ic-refresh"></use></svg>Load More</button>
        </div>
      </div>
    </div>
  </div>

  <footer>Astro Point 2026</footer>
</div>

<!-- ============================= CONFIRM MODAL ============================= -->
<div class="modal-overlay" id="confirmModal">
  <div class="modal-box">
    <button class="modal-close" onclick="closeConfirmModal()"><svg class="ic ic-sm"><use href="#ic-x"></use></svg></button>
    <h3 id="confirmTitle"><svg class="ic ic-lg" style="color:var(--red)"><use href="#ic-alert-triangle"></use></svg>Are you sure?</h3>
    <p id="confirmMessage"></p>
    <div class="btns" style="margin-top:14px;">
      <button class="danger" id="confirmActionBtn" onclick="runConfirmedAction()">Confirm</button>
      <button class="ghost" onclick="closeConfirmModal()">Cancel</button>
    </div>
  </div>
</div>

<div class="toast" id="toast"></div>

<script>
/* ===================================================================================
   state
   All the page's "memory" lives in these plain variables -- there's no framework
   here, just a handful of functions that read the DOM, call the ESP32's JSON API,
   and write the DOM back out again.
=================================================================================== */
let currentTab = 'dash';                                   // which tab is currently visible
let blockSearchTimer = null, indivSearchTimer = null;       // debounce timers for the search boxes
let currentBlockStudentId = null, currentBlockStudent = null;   // who's selected on the Block tab
let currentIndivStudentId = null;                           // who's selected on the Individual tab
let logsOffset = 0, logsLimit = 25, logsTotal = 0;           // Logs tab pagination state
let indivHistoryOffset = 0, indivHistoryLimit = 25, indivHistoryTotal = 0;   // Individual tab's history pagination
let confirmCallback = null;                                  // the function to run if the confirm modal's "Confirm" is pressed
let blockCountdownTimer = null;                              // setInterval id for the live block-expiry countdown

/* ===================================================================================
   small helpers
=================================================================================== */
// Shorthand for document.getElementById -- used everywhere below instead of the
// full name, since this file reaches into the DOM by id constantly.
function qs(id){ return document.getElementById(id); }

// Shows a brief floating message at the bottom of the screen (success/warning/
// danger coloring via `kind`). Re-triggering it resets the auto-hide timer, so a
// second toast while one is already showing doesn't get cut short.
function showToast(msg, kind){
  const t = qs('toast');
  t.textContent = msg;
  t.className = 'toast show' + (kind ? (' ' + kind) : '');
  clearTimeout(t._hideTimer);
  t._hideTimer = setTimeout(()=>{ t.className = 'toast'; }, 3200);
}

// Purely cosmetic: on every button click anywhere on the page, spawns a little
// expanding circle at the exact click point (the Material-style "ripple" effect)
// and removes it once its CSS animation (see .ripple/@keyframes rippleAnim) ends.
document.addEventListener('click', function(e){
  const btn = e.target.closest('button');
  if (!btn) return;
  const r = btn.getBoundingClientRect();
  const circle = document.createElement('span');
  circle.className = 'ripple';
  const d = Math.max(r.width, r.height);   // circle big enough to cover the whole button
  circle.style.width = circle.style.height = d + 'px';
  circle.style.left = (e.clientX - r.left - d/2) + 'px';
  circle.style.top = (e.clientY - r.top - d/2) + 'px';
  btn.appendChild(circle);
  setTimeout(()=>circle.remove(), 600);
});

// The one function every call to the ESP32's REST API goes through: wraps
// fetch() with JSON encoding/decoding so the rest of this file just does
// `await api('GET', '/api/whatever')` and gets back a plain JS object.
async function api(method, path, body){
  const opts = { method };
  if (body !== undefined) {
    opts.headers = { 'Content-Type': 'application/json' };
    opts.body = JSON.stringify(body);
  }
  const res = await fetch(path, opts);
  return res.json();
}

// ---- formatting helpers: turn raw epoch-ms numbers (or byte counts) from the
// API into the human-readable strings shown throughout the dashboard ----
function fmtDateTime(ms){
  if (!ms || ms <= 0) return '&ndash;&ndash;';
  const d = new Date(ms);
  return d.toLocaleDateString(undefined,{month:'short',day:'numeric'}) + ', ' + d.toLocaleTimeString(undefined,{hour:'2-digit',minute:'2-digit'});
}
function fmtTime(ms){
  if (!ms || ms <= 0) return '&ndash;&ndash;';
  return new Date(ms).toLocaleTimeString(undefined,{hour:'2-digit',minute:'2-digit',second:'2-digit'});
}
// How long the device has been powered on, e.g. "2d 4h 13m" -- for Settings' "Device uptime" row.
function fmtUptime(ms){
  const s = Math.floor(ms/1000);
  const d = Math.floor(s/86400), h = Math.floor((s%86400)/3600), m = Math.floor((s%3600)/60);
  if (d>0) return d+'d '+h+'h '+m+'m';
  if (h>0) return h+'h '+m+'m';
  return m+'m '+(s%60)+'s';
}
// A countdown-style duration, e.g. "1d 2h 5m 30s" -- used for the Block tab's
// live "time remaining" display. Unlike fmtUptime, always shows seconds.
function fmtDuration(ms){
  if (ms <= 0) return '0s';
  let s = Math.floor(ms/1000);
  const d = Math.floor(s/86400); s %= 86400;
  const h = Math.floor(s/3600); s %= 3600;
  const m = Math.floor(s/60); s %= 60;
  let out = '';
  if (d>0) out += d+'d ';
  if (h>0 || d>0) out += h+'h ';
  if (m>0 || h>0 || d>0) out += m+'m ';
  out += s+'s';
  return out.trim();
}
// Bytes -> "B"/"KB"/"MB", for Settings' "Stored scan history" size display.
function fmtBytes(n){
  if (n < 1024) return n + ' B';
  if (n < 1024*1024) return (n/1024).toFixed(1) + ' KB';
  return (n/1024/1024).toFixed(2) + ' MB';
}
// HTML-escapes a string before it's inserted via innerHTML -- every student name,
// group, etc. that came from user input (typed in the Add Student form) goes
// through this first, so a name containing e.g. "<script>" can't inject markup
// into the page (a stored-XSS guard, since that text is saved and redisplayed
// later from the roster/log file).
function esc(s){
  return String(s == null ? '' : s)
    .replace(/&/g,'&amp;').replace(/</g,'&lt;').replace(/>/g,'&gt;')
    .replace(/"/g,'&quot;').replace(/'/g,'&#39;');
}
// "Ahmed Samir" -> "AS", for the round avatar circles in search results/profiles.
function initials(name){
  if (!name) return '?';
  const parts = name.trim().split(/\s+/);
  return (parts[0][0] + (parts[1] ? parts[1][0] : '')).toUpperCase();
}
// Turns a log entry's raw `result` string (from config.h's RESULT_* constants)
// into the little colored pill shown in every history table.
function resultBadge(result){
  if (result === 'accepted') return '<span class="result-badge accepted"><svg class="ic ic-sm"><use href="#ic-check-circle"></use></svg>Accepted</span>';
  if (result === 'rejected_blocked') return '<span class="result-badge rejected_blocked"><svg class="ic ic-sm"><use href="#ic-ban"></use></svg>Blocked</span>';
  return '<span class="result-badge rejected_unknown"><svg class="ic ic-sm"><use href="#ic-x-circle"></use></svg>Unknown Card</span>';
}
// Turns a log entry's raw `action` string (ACTION_CHECKIN/ACTION_CHECKOUT/"") into
// the label shown in history tables.
function actionLabel(action){
  if (action === 'checkin') return 'Check-in';
  if (action === 'checkout') return 'Check-out';
  return '&ndash;&ndash;';
}

/* ===================================================================================
   tabs
=================================================================================== */
// Called by each nav button's onclick. Switches which <div class="tabpage"> is
// visible, and kicks off that tab's own data load so it's never left showing
// stale "--" placeholders from before it was last opened.
function showTab(tab){
  currentTab = tab;
  document.querySelectorAll('.tab-btn').forEach(b => b.classList.toggle('active', b.dataset.tab === tab));
  document.querySelectorAll('.tabpage').forEach(p => p.classList.remove('active'));
  // 'dash' -> #tabDash, 'settings' -> #tabSettings, etc. (id is just "tab" + Capitalized name)
  qs('tab' + tab.charAt(0).toUpperCase() + tab.slice(1)).classList.add('active');
  if (tab === 'dash') { refreshStats(); refreshRecent(); }
  if (tab === 'settings') { refreshSettingsInfo(); }
  if (tab === 'logs' && logsOffset === 0) { loadLogs(true); }   // only reload if this is the first visit this session
}

/* ===================================================================================
   clock sync + connection status
   See clock.h's header comment on the ESP32 side for the full "no RTC, no
   internet" explanation -- this is the browser half of that mechanism.
=================================================================================== */
// Sends this browser's own idea of the current time (and timezone offset) to the
// device, so it can compute real calendar timestamps for logs and block expiry.
// Called once on page load and then every 5 minutes (see the "boot" section
// below), so the device's clock stays accurate for as long as a browser is open.
async function syncClock(){
  try {
    await api('POST', '/api/time', { epochMs: Date.now(), tzOffsetMin: new Date().getTimezoneOffset() });
  } catch(e) {}
}

// Polled every few seconds to drive the header's green/red "Connected" dot --
// a simple heartbeat: if /api/status fails (e.g. Wi-Fi briefly drops), the dot
// flips to "Disconnected" until the next successful poll.
async function pollConnection(){
  try {
    const s = await api('GET', '/api/status');
    qs('connDot').className = 'dot-pulse';
    qs('connText').textContent = 'Connected';
  } catch(e) {
    qs('connDot').className = 'dot-pulse off';
    qs('connText').textContent = 'Disconnected';
  }
}

/* ===================================================================================
   dashboard
=================================================================================== */
// Pulls /api/stats and fills in every number on the Dashboard tab's stat cards,
// plus redraws the 7-day bar chart. Called on tab-switch and then polled every
// few seconds while the Dashboard tab is open (see the "boot" section).
async function refreshStats(){
  try {
    const s = await api('GET', '/api/stats');
    qs('statTotal').querySelector('.value').textContent = s.totalStudents;
    qs('statPresent').querySelector('.value').textContent = s.presentNow;
    qs('statScansToday').querySelector('.value').textContent = s.scansToday;
    qs('statAccepted').querySelector('.value').textContent = s.acceptedToday;
    qs('statRejected').querySelector('.value').textContent = s.rejectedToday;
    qs('statCheckInOut').querySelector('.value').textContent = s.checkinsToday + ' / ' + s.checkoutsToday;
    renderWeeklyChart(s.last7);
  } catch(e) {}
}

// Builds the CSS-only bar chart (no charting library -- just one <div> per day,
// whose height is a percentage of that week's busiest day) from the 7-element
// `last7` array /api/stats returns ([0]=6 days ago ... [6]=today).
function renderWeeklyChart(last7){
  const wrap = qs('weeklyChart');
  if (!last7) return;
  const max = Math.max(1, ...last7);   // avoid divide-by-zero if every day is 0
  const days = [];
  const now = new Date();
  for (let i = 6; i >= 0; i--){
    const d = new Date(now); d.setDate(now.getDate() - i);
    days.push(d.toLocaleDateString(undefined,{weekday:'short'}));   // "Mon", "Tue", ...
  }
  wrap.innerHTML = last7.map((v,i) => {
    const pct = Math.max(3, Math.round((v/max)*100));   // at least 3% tall so a 0-day bar is still visible
    const isToday = i === 6;
    return '<div class="chart-col"><div class="bar-count">'+v+'</div><div class="bar'+(isToday?' today':'')+'" style="height:'+pct+'%"></div><div class="bar-label">'+days[i]+'</div></div>';
  }).join('');
}

// Fills the Dashboard tab's "Recent Activity" table from /api/recent's last-10
// ring buffer -- cheap enough to poll every few seconds.
async function refreshRecent(){
  try {
    const r = await api('GET', '/api/recent');
    const rows = r.recent || [];
    qs('recentEmpty').style.display = rows.length ? 'none' : '';
    qs('recentBody').innerHTML = rows.map(e => (
      '<tr><td class="t-time">'+fmtTime(e.epochMs)+'</td>'+
      '<td class="t-name'+(e.studentId ? '' : ' unknown')+'">'+esc(e.name || 'Unknown card')+'</td>'+
      '<td>'+actionLabel(e.action)+'</td>'+
      '<td>'+resultBadge(e.result)+'</td></tr>'
    )).join('');
  } catch(e) {}
}

/* ===================================================================================
   settings -- add student wizard
   Mirrors the server-side state machine in attendance.h (idle -> waiting ->
   captured): this is the browser half that shows the right box for each state
   and polls the server to know when to move to the next one.
=================================================================================== */
let addCardPollTimer = null;   // setTimeout id for the in-progress status poll, so it can be cancelled

// Shows exactly one of the three wizard boxes (idle / waiting-for-card /
// captured-with-form) and hides the other two.
function showWizardState(state){
  qs('wizardIdle').style.display = state === 'idle' ? '' : 'none';
  qs('wizardWaiting').style.display = state === 'waiting' ? '' : 'none';
  qs('wizardCaptured').style.display = state === 'captured' ? '' : 'none';
}

// "Scan New Card" button: tells the server to start capturing the next tap,
// then starts polling for it to happen.
async function startScanCard(){
  await api('POST', '/api/students/wait-for-card');
  showWizardState('waiting');
  pollAddCardStatus();
}

// Cancels the wait/capture (the "Cancel" button in either the waiting or
// captured box) and clears the registration form fields back to empty.
async function cancelScanCard(){
  await api('POST', '/api/students/wait-for-card/cancel');
  clearTimeout(addCardPollTimer);
  qs('newStudName').value = ''; qs('newStudPhone').value = ''; qs('newStudGroup').value = '';
  showWizardState('idle');
}

// Repeatedly asks the server "has a card been captured yet?" while in waiting
// mode, re-scheduling itself every 900ms until the state changes to "captured"
// (then shows the registration form) or back to "idle" (e.g. it timed out).
// On a request failure (e.g. a brief Wi-Fi hiccup) it backs off to 1500ms and
// tries again rather than giving up.
async function pollAddCardStatus(){
  try {
    const s = await api('GET', '/api/students/wait-for-card/status');
    if (s.state === 'waiting') {
      addCardPollTimer = setTimeout(pollAddCardStatus, 900);
    } else if (s.state === 'captured') {
      qs('capturedUidText').textContent = s.uid;
      qs('capturedWarning').innerHTML = s.alreadyRegistered
        ? '<div class="warn-box"><svg class="ic ic-sm"><use href="#ic-alert-triangle"></use></svg>This card is already registered to <b>'+esc(s.existingName)+'</b>. Saving will fail &mdash; cancel and use a different card, or remove that student first.</div>'
        : '';
      showWizardState('captured');
    } else {
      showWizardState('idle');
    }
  } catch(e) {
    addCardPollTimer = setTimeout(pollAddCardStatus, 1500);
  }
}

// "Save Student" button: sends the name/phone/group typed into the captured
// box's form. The card's UID itself is never sent -- the server already knows
// it from its own capture state (see web_server.h's handlePostStudent()).
async function submitNewStudent(){
  const name = qs('newStudName').value.trim();
  if (!name) { showToast('Please enter the student name', 'warning'); return; }
  const body = { name, phone: qs('newStudPhone').value.trim(), group: qs('newStudGroup').value.trim() };
  const r = await api('POST', '/api/students', body);
  if (r.ok) {
    showToast('Student added successfully', 'success');
    qs('newStudName').value = ''; qs('newStudPhone').value = ''; qs('newStudGroup').value = '';
    showWizardState('idle');
    refreshStats();
  } else {
    showToast(r.message || 'Could not save student', 'danger');
  }
}

// Fills in the Settings tab's "Data & Storage" and "Network & Device" cards --
// called every time that tab is opened (see showTab()).
async function refreshSettingsInfo(){
  try {
    const st = await api('GET', '/api/status');
    qs('netSsid').textContent = st.ssid;
    qs('netIp').textContent = st.ip;
    qs('netUptime').textContent = fmtUptime(st.uptime);
    qs('netClock').textContent = st.timeSynced ? 'Synced' : 'Not synced yet';
    const s = await api('GET', '/api/stats');
    qs('logsCountInfo').textContent = s.totalScansAllTime + ' records (' + fmtBytes(s.logsFileBytes) + ')';
  } catch(e) {}
}

// "Clear All Logs" button: asks for confirmation first (this is a permanent,
// unrecoverable action) before actually calling the clear endpoint.
function confirmClearLogs(){
  openConfirmModal('Clear all logs?', 'This permanently deletes every stored scan record from the ESP32. This cannot be undone.', async () => {
    const r = await api('POST', '/api/logs/clear');
    if (r.ok) { showToast('All logs cleared', 'success'); refreshSettingsInfo(); refreshRecent(); refreshStats(); }
  });
}

/* ===================================================================================
   block tab
=================================================================================== */
// Debounces the search box: waits 250ms after the user stops typing before
// actually querying the server, so every keystroke doesn't fire its own request.
function onBlockSearchInput(){
  clearTimeout(blockSearchTimer);
  blockSearchTimer = setTimeout(searchBlockStudents, 250);
}

// Queries /api/students with whatever's in the search box and renders the
// matching students as a clickable result list (click -> selectBlockStudent()).
async function searchBlockStudents(){
  const q = qs('blockSearchInput').value.trim();
  qs('blockEmpty').style.display = q ? 'none' : '';
  if (!q) { qs('blockResults').innerHTML = ''; return; }
  const r = await api('GET', '/api/students?query=' + encodeURIComponent(q) + '&limit=20');
  const list = r.students || [];
  qs('blockEmpty').style.display = list.length ? 'none' : '';
  if (!list.length) qs('blockEmpty').querySelector('div').textContent = 'No students match "' + q + '"';
  qs('blockResults').innerHTML = list.map(s => (
    '<div class="result-item" onclick="selectBlockStudent('+s.id+')">'+
      '<div class="result-avatar">'+initials(s.name)+'</div>'+
      '<div class="result-info"><div class="result-name">'+esc(s.name)+'</div><div class="result-meta">'+esc(s.group||'&ndash;')+' &middot; ID '+s.id+'</div></div>'+
      '<div class="result-tags">'+(s.blocked ? '<span class="pill blocked">Blocked</span>' : '<span class="pill '+(s.present?'present':'absent')+'">'+(s.present?'Present':'Absent')+'</span>')+'</div>'+
    '</div>'
  )).join('');
}

// Clicking a search result: loads that student's full record and shows the
// profile card (which then shows either the block form or the active-block
// countdown, depending on their current state).
async function selectBlockStudent(id){
  const r = await api('GET', '/api/student?id=' + id);
  if (!r.ok && !r.student) { showToast('Student not found', 'danger'); return; }
  currentBlockStudentId = id;
  currentBlockStudent = r.student;
  renderBlockProfile();
  qs('blockProfileCard').style.display = '';
}

// Draws the Block tab's profile card for `currentBlockStudent`, and switches
// between showing the block-duration form (not currently blocked) or the
// live countdown + "Unblock Now" button (currently blocked).
function renderBlockProfile(){
  const s = currentBlockStudent;
  qs('blockProfileCard').style.display = '';
  qs('blockAvatar').textContent = initials(s.name);
  qs('blockName').textContent = s.name;
  qs('blockGroup').textContent = s.group || '&ndash;&ndash;';
  qs('blockUid').textContent = s.uid;
  qs('blockStatusText').innerHTML = s.blocked
    ? '<span class="pill blocked">Blocked</span>'
    : ('<span class="pill '+(s.present?'present':'absent')+'">'+(s.present?'Checked in':'Checked out')+'</span>');

  clearInterval(blockCountdownTimer);
  if (s.blocked) {
    qs('blockActiveBox').style.display = '';
    qs('blockFormBox').style.display = 'none';
    // Ticks the countdown down locally every second (purely a UI illusion --
    // it doesn't re-ask the server each second); once it should have expired,
    // re-fetches the real student record to confirm the block actually lifted.
    let remaining = s.remainingMs || 0;
    const tick = () => {
      qs('blockCountdown').textContent = remaining > 0 ? fmtDuration(remaining) : 'Expiring&hellip;';
      remaining -= 1000;
      if (remaining < -3000) { selectBlockStudent(currentBlockStudentId); }
    };
    tick();
    blockCountdownTimer = setInterval(tick, 1000);
  } else {
    qs('blockActiveBox').style.display = 'none';
    qs('blockFormBox').style.display = '';
  }
}

// "Block Student" button: reads the three duration fields (they simply add
// together on the server -- see attendance.h's blockStudent()) and submits them.
async function submitBlock(){
  const minutes = parseInt(qs('blockMinutes').value) || 0;
  const hours = parseInt(qs('blockHours').value) || 0;
  const days = parseInt(qs('blockDays').value) || 0;
  if (minutes === 0 && hours === 0 && days === 0) { showToast('Enter a block duration', 'warning'); return; }
  const r = await api('POST', '/api/student/block?id=' + currentBlockStudentId, { minutes, hours, days });
  if (r.ok) {
    showToast('Student blocked', 'success');
    currentBlockStudent = r.student;
    renderBlockProfile();
    qs('blockMinutes').value = 0; qs('blockHours').value = 0; qs('blockDays').value = 0;
  } else {
    showToast(r.message || 'Could not block student', 'danger');
  }
}

// "Unblock Now" button: lifts the block immediately regardless of time left.
async function submitUnblock(){
  const r = await api('POST', '/api/student/unblock?id=' + currentBlockStudentId);
  if (r.ok) {
    showToast('Student unblocked', 'success');
    currentBlockStudent = r.student;
    renderBlockProfile();
  }
}

/* ===================================================================================
   logs / history tab
=================================================================================== */
// Debounces the search box and the result-filter <select> alike -- either one
// changing triggers a fresh, reset query after a short pause.
function onLogsFilterChanged(){
  clearTimeout(blockSearchTimer);
  blockSearchTimer = setTimeout(() => loadLogs(true), 300);
}

// Loads one page of the Logs tab's history table from /api/logs, using
// whatever's currently in the search box + result filter. `reset=true` means
// "this is a fresh query" (clear the table and start from offset 0); `false`
// means "Load More" (append the next page onto what's already shown).
async function loadLogs(reset){
  if (reset) { logsOffset = 0; qs('logsBody').innerHTML = ''; }
  const q = qs('logsSearchInput').value.trim();
  const result = qs('logsResultFilter').value;
  const r = await api('GET', '/api/logs?query=' + encodeURIComponent(q) + '&result=' + result + '&limit=' + logsLimit + '&offset=' + logsOffset);
  const rows = r.logs || [];
  logsTotal = r.total || 0;
  appendLogRows('logsBody', rows, true);
  logsOffset += rows.length;
  qs('logsEmpty').style.display = (logsOffset === 0) ? '' : 'none';
  qs('btnLoadMoreLogs').style.display = (logsOffset < logsTotal) ? '' : 'none';
  qs('logsTotalInfo').textContent = logsTotal ? ('Showing ' + logsOffset + ' of ' + logsTotal + ' records') : '';
}
function loadMoreLogs(){ loadLogs(false); }

// Renders a batch of log rows into the given <tbody>, appending (not replacing)
// so "Load More" just grows the table. `withGroup` toggles the extra "Group"
// column, since the Logs tab shows it but the Individual tab's history (which
// is already scoped to one student) doesn't need to repeat it.
function appendLogRows(bodyId, rows, withGroup){
  const html = rows.map(e => (
    '<tr><td class="t-time">'+fmtDateTime(e.epochMs)+'</td>'+
    '<td class="t-name'+(e.studentId ? '' : ' unknown')+'">'+esc(e.name || 'Unknown card')+'</td>'+
    (withGroup ? '<td>'+esc(e.group || '&ndash;')+'</td>' : '') +
    '<td>'+actionLabel(e.action)+'</td>'+
    '<td>'+resultBadge(e.result)+'</td></tr>'
  )).join('');
  qs(bodyId).insertAdjacentHTML('beforeend', html);
}

/* ===================================================================================
   individual tab
=================================================================================== */
function onIndivSearchInput(){
  clearTimeout(indivSearchTimer);
  indivSearchTimer = setTimeout(searchIndividual, 250);
}

// Same pattern as the Block tab's search: query /api/students and render a
// clickable result list (click -> openIndividualProfile()).
async function searchIndividual(){
  const q = qs('indivSearchInput').value.trim();
  qs('indivEmpty').style.display = q ? 'none' : '';
  if (!q) { qs('indivResults').innerHTML = ''; return; }
  const r = await api('GET', '/api/students?query=' + encodeURIComponent(q) + '&limit=20');
  const list = r.students || [];
  qs('indivEmpty').style.display = list.length ? 'none' : '';
  if (!list.length) qs('indivEmpty').querySelector('div').textContent = 'No students match "' + q + '"';
  qs('indivResults').innerHTML = list.map(s => (
    '<div class="result-item" onclick="openIndividualProfile('+s.id+')">'+
      '<div class="result-avatar">'+initials(s.name)+'</div>'+
      '<div class="result-info"><div class="result-name">'+esc(s.name)+'</div><div class="result-meta">'+esc(s.group||'&ndash;')+' &middot; ID '+s.id+'</div></div>'+
      '<div class="result-tags">'+(s.blocked ? '<span class="pill blocked">Blocked</span>' : '<span class="pill '+(s.present?'present':'absent')+'">'+(s.present?'Present':'Absent')+'</span>')+'</div>'+
    '</div>'
  )).join('');
}

// Clicking a search result: switches from the search view to the full profile
// view, fills in every field, and loads the first page of their complete scan
// history (check-ins, check-outs, and any rejected/blocked attempts).
async function openIndividualProfile(id){
  const r = await api('GET', '/api/student?id=' + id);
  if (!r.student) { showToast('Student not found', 'danger'); return; }
  const s = r.student;
  currentIndivStudentId = id;
  qs('indivAvatar').textContent = initials(s.name);
  qs('indivName').textContent = s.name;
  qs('indivGroup').textContent = s.group || '&ndash;&ndash;';
  qs('indivUid').textContent = s.uid;
  qs('indivPhone').textContent = s.phone || '&ndash;&ndash;';
  qs('indivPresent').innerHTML = '<span class="pill '+(s.present?'present':'absent')+'">'+(s.present?'Checked in':'Checked out')+'</span>';
  qs('indivBlocked').innerHTML = s.blocked ? '<span class="pill blocked">Blocked ('+fmtDuration(s.remainingMs||0)+' left)</span>' : '<span class="pill ok">Not blocked</span>';

  qs('indivSearchCard').style.display = 'none';
  qs('indivProfileWrap').style.display = '';
  indivHistoryOffset = 0;
  qs('indivHistoryBody').innerHTML = '';
  loadIndivHistory(true);
}

// "Back to search" button/link: swaps the profile view back out for the search view.
function backToIndividualSearch(){
  qs('indivProfileWrap').style.display = 'none';
  qs('indivSearchCard').style.display = '';
}

// Loads one page of the currently-open student's full history from /api/logs,
// filtered by their studentId -- same reset/append pagination pattern as the
// Logs tab's loadLogs().
async function loadIndivHistory(reset){
  if (reset) { indivHistoryOffset = 0; qs('indivHistoryBody').innerHTML = ''; }
  const r = await api('GET', '/api/logs?studentId=' + currentIndivStudentId + '&limit=' + indivHistoryLimit + '&offset=' + indivHistoryOffset);
  const rows = r.logs || [];
  indivHistoryTotal = r.total || 0;
  const html = rows.map(e => (
    '<tr><td class="t-time">'+fmtDateTime(e.epochMs)+'</td>'+
    '<td>'+actionLabel(e.action)+'</td>'+
    '<td>'+resultBadge(e.result)+'</td></tr>'
  )).join('');
  qs('indivHistoryBody').insertAdjacentHTML('beforeend', html);
  indivHistoryOffset += rows.length;
  qs('indivHistoryEmpty').style.display = (indivHistoryOffset === 0) ? '' : 'none';
  qs('btnLoadMoreIndiv').style.display = (indivHistoryOffset < indivHistoryTotal) ? '' : 'none';
}
function loadMoreIndivHistory(){ loadIndivHistory(false); }

// The trash-can button on a student's profile: confirms first (deletion is
// permanent for the roster entry, though their log history stays intact --
// see storage.h's deleteStudentById()), then removes them and returns to search.
function confirmDeleteStudent(){
  const name = esc(qs('indivName').textContent);
  openConfirmModal('Remove ' + name + '?', 'Their profile and card registration will be deleted. Their past attendance history stays in the Logs tab. This cannot be undone.', async () => {
    const r = await api('DELETE', '/api/student?id=' + currentIndivStudentId);
    if (r.ok) { showToast('Student removed', 'success'); backToIndividualSearch(); searchIndividual(); }
  });
}

/* ===================================================================================
   generic confirm modal
   One shared "are you sure?" dialog used by every destructive action (clearing
   logs, deleting a student) instead of a separate modal per action -- the caller
   just supplies the title/message text and a callback to run if confirmed.
=================================================================================== */
// Opens the modal with custom text and remembers which function to call if the
// user actually clicks "Confirm".
function openConfirmModal(title, message, onConfirm){
  qs('confirmTitle').innerHTML = '<svg class="ic ic-lg" style="color:var(--red)"><use href="#ic-alert-triangle"></use></svg>' + title;
  qs('confirmMessage').textContent = message;
  confirmCallback = onConfirm;
  qs('confirmModal').classList.add('show');
}
// Closes the modal without running anything -- used by both the "Cancel"
// button and the X close button.
function closeConfirmModal(){
  qs('confirmModal').classList.remove('show');
  confirmCallback = null;
}
// The "Confirm" button: runs whatever callback openConfirmModal() was given,
// then closes the modal.
function runConfirmedAction(){
  const cb = confirmCallback;
  closeConfirmModal();
  if (cb) cb();
}

/* ===================================================================================
   boot
   Runs once the page has fully loaded, and sets up the page's only three
   recurring timers.
=================================================================================== */
window.addEventListener('load', () => {
  syncClock();        // tell the device what time it is, right away
  pollConnection();    // show a connection status immediately rather than waiting for the first interval tick
  refreshStats();
  refreshRecent();

  setInterval(syncClock, 5 * 60 * 1000);      // re-sync the clock every 5 minutes, in case of drift
  setInterval(pollConnection, 5000);            // keep the header's connected/disconnected dot live
  // Only refresh the Dashboard tab's own data while it's the tab actually being
  // looked at -- no point polling stats/recent scans for a tab that's hidden.
  setInterval(() => { if (currentTab === 'dash') { refreshStats(); refreshRecent(); } }, 4000);
});
</script>

</body>
</html>
)rawliteral";
