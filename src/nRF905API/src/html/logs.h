#ifndef __LOGS_H__
#define __LOGS_H__

#include "../../board.h"			// PROGMEM
#include "../../nRF905API.h"			// FIRMWARE_VERSION

/* Device log page: shows /api/v1/log.json */
const char HTML_LOGS_PAGE[] PROGMEM = R"rawhtml(<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>nRF905 logs</title>
<link rel="icon" href="/favicon.ico">
<link rel="stylesheet" href="/s/style.css?v=)rawhtml" FIRMWARE_VERSION R"rawhtml(">
</head>
<body>
<header class="bar"><a class="brand" href="/">nRF905<b>//</b>API</a><nav><a href="/fan/">Control</a><a href="/logs/" aria-current="page">Logs</a><a href="/cfglang">Setup</a></nav></header>
<main>
<div class="title">Device logs</div>

<section class="card">
	<div class="card-head"><span class="legend">Device</span><span class="actions"><button class="ghost" id="download">Download</button><button class="ghost" id="refresh">Refresh</button></span></div>
	<div class="stats">
		<div class="stat"><span>Uptime</span><b id="d-up">&mdash;</b></div>
		<div class="stat"><span>Free memory</span><b id="d-heap">&mdash;</b></div>
		<div class="stat"><span>Largest block</span><b id="d-block">&mdash;</b></div>
		<div class="stat"><span>Last restart</span><b class="small" id="d-reset">&mdash;</b></div>
	</div>
</section>

<section class="card">
	<div class="card-head"><span class="legend">Current log</span><label class="check"><input type="checkbox" id="auto" checked> Auto-refresh</label></div>
	<pre class="log tall" id="log"></pre>
</section>

<section class="card">
	<div class="card-head"><span class="legend">Before last restart</span></div>
	<pre class="log tall" id="prev"></pre>
</section>
</main>
<footer>Firmware v)rawhtml" FIRMWARE_VERSION R"rawhtml(</footer>
<script>
const $ = id => document.getElementById(id);
let last = null, timer = null, busy = false;

function kb(n) {
	return (n / 1024).toFixed(1) + ' KB';
}

function uptime(ms) {
	let s = Math.floor(ms / 1000);
	const d = Math.floor(s / 86400); s %= 86400;
	const h = Math.floor(s / 3600); s %= 3600;
	const m = Math.floor(s / 60); s %= 60;
	return (d ? d + 'd ' : '') + (d || h ? h + 'h ' : '') + m + 'm ' + s + 's';
}

function fill(el, text, empty) {
	const atEnd = el.scrollTop + el.clientHeight >= el.scrollHeight - 8;
	el.textContent = text || empty;
	if (atEnd) el.scrollTop = el.scrollHeight;
}

async function load() {
	if (busy) return;
	busy = true;
	try {
		const r = await fetch('/api/v1/log.json', {cache: 'no-store'});
		last = await r.json();
		$('d-up').textContent = uptime(last.uptime_ms);
		$('d-heap').textContent = kb(last.free_heap);
		$('d-block').textContent = kb(last.largest_free_block);
		$('d-reset').textContent = last.reset_cause;
		fill($('log'), last.log, 'Nothing logged yet.');
		fill($('prev'), last.previous_log, 'Nothing kept: the last start was a power-on, or nothing was logged before it.');
	} catch (e) {
		$('d-reset').textContent = 'unreachable';
	} finally {
		busy = false;
	}
}

function schedule() {
	clearInterval(timer);
	if ($('auto').checked) timer = setInterval(load, 5000);
}

$('refresh').onclick = load;
$('auto').onchange = schedule;
$('download').onclick = () => {
	if (!last) return;
	const text = 'nRF905 API v)rawhtml" FIRMWARE_VERSION R"rawhtml(\nSaved ' + new Date().toISOString() +
		'\nUptime: ' + uptime(last.uptime_ms) + '\nLast restart: ' + last.reset_cause +
		'\nFree memory: ' + last.free_heap + ' bytes, largest block: ' + last.largest_free_block + ' bytes' +
		'\n\n=== Before last restart ===\n' + last.previous_log + '\n=== Current log ===\n' + last.log;
	const a = document.createElement('a');
	a.href = URL.createObjectURL(new Blob([text], {type: 'text/plain'}));
	a.download = 'nrf905-log-' + new Date().toISOString().slice(0, 19).replace(/:/g, '') + '.txt';
	a.click();
};
load();
schedule();
</script>
</body>
</html>
)rawhtml";

#endif
