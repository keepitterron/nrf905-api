#ifndef __CONTROL_H__
#define __CONTROL_H__

#include "../../board.h"			// PROGMEM
#include "../../nRF905API.h"			// FIRMWARE_VERSION

/* Fan control page: tests the fan API endpoints from the browser */
const char HTML_CONTROL_PAGE[] PROGMEM = R"rawhtml(<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>nRF905 fan control</title>
<link rel="icon" href="/favicon.ico">
<link rel="stylesheet" href="/s/style.css?v=)rawhtml" FIRMWARE_VERSION R"rawhtml(">
</head>
<body>
<header class="bar"><a class="brand" href="/">nRF905<b>//</b>API</a><nav><a href="/fan/" aria-current="page">Control</a><a href="/logs/">Logs</a><a href="/cfglang">Setup</a></nav></header>
<main>
<div class="title">Fan control</div>

<section class="card">
	<div class="card-head"><span class="legend">Status</span><button class="ghost" id="refresh">Refresh</button></div>
	<div class="stats">
		<div class="stat"><span>Speed</span><b id="s-speed">&mdash;</b></div>
		<div class="stat"><span>Output</span><b id="s-pct">&mdash;</b></div>
		<div class="stat"><span>Voltage</span><b id="s-volt">&mdash;</b></div>
		<div class="stat"><span>Timer</span><b id="s-timer">&mdash;</b></div>
	</div>
	<div class="meter"><i id="s-bar"></i></div>
	<div class="hint" id="s-time">Reading fan&hellip;</div>
</section>

<section class="card">
	<div class="card-head"><span class="legend">Speed</span></div>
	<div class="seg" id="speeds">
		<button data-speed="low">Low</button><button data-speed="medium">Medium</button><button data-speed="high">High</button><button data-speed="max">Max</button>
	</div>
	<label class="field"><span>Timer in minutes (0 = no timer)</span><input type="number" id="timer" min="0" max="255" value="0"></label>
</section>

<section class="card">
	<div class="card-head"><span class="legend">Voltage</span><output id="v-out">3.0 V</output></div>
	<div class="row"><input type="range" id="volt" min="0" max="10" step="0.1" value="3"><button id="v-set">Set</button></div>
</section>

<section class="card">
	<div class="card-head"><span class="legend">API log</span><button class="ghost" id="clear">Clear</button></div>
	<div class="log" id="log"></div>
</section>
</main>
<footer>Firmware v)rawhtml" FIRMWARE_VERSION R"rawhtml(</footer>
<script>
const $ = id => document.getElementById(id);
const names = {auto: 'Auto', low: 'Low', medium: 'Medium', high: 'High', max: 'Max'};
let busy = false;

function log(text, cls) {
	const d = document.createElement('div');
	d.className = cls;
	d.textContent = text;
	$('log').prepend(d);
}

function lock(on) {
	busy = on;
	document.body.classList.toggle('busy', on);
	document.querySelectorAll('button').forEach(b => b.disabled = on);
}

async function call(path) {
	if (busy) return null;
	lock(true);
	const t = performance.now();
	log('> GET ' + path, 'req');
	try {
		const r = await fetch(path, {cache: 'no-store'});
		const j = await r.json();
		log('< ' + j.result + ' in ' + Math.round(performance.now() - t) + ' ms\n' + JSON.stringify(j, null, 1), j.result === 'ok' ? 'ok' : 'err');
		return j;
	} catch (e) {
		log('! ' + e, 'err');
		return null;
	} finally {
		lock(false);
	}
}

function showVoltage(v) {
	$('volt').value = v;
	$('v-out').textContent = (+v).toFixed(1) + ' V';
}

function show(j) {
	const d = j && j.devices && Object.values(j.devices)[0];
	if (!d) {
		$('s-time').textContent = 'No reply from the fan at ' + new Date().toLocaleTimeString();
		return;
	}
	$('s-speed').textContent = names[d.speed] || d.speed;
	$('s-pct').textContent = d.percentage + '%';
	$('s-volt').textContent = d.voltage.toFixed(1) + ' V';
	$('s-timer').textContent = d.timer ? 'On' : 'Off';
	$('s-bar').style.width = Math.min(100, d.percentage) + '%';
	$('s-time').textContent = 'Read at ' + new Date().toLocaleTimeString();
	document.querySelectorAll('#speeds button').forEach(b => b.classList.toggle('on', b.dataset.speed === d.speed));
	showVoltage(d.voltage);
}

async function status() {
	show(await call('/api/v2/fan/status.json'));
}

async function command(path) {
	const j = await call(path);
	if (j && j.result === 'ok') await status();
}

document.querySelectorAll('#speeds button').forEach(b => b.onclick = () => {
	const t = parseInt($('timer').value, 10) || 0;
	command('/api/v2/fan/setspeed.json?speed=' + b.dataset.speed + (t > 0 ? '&timer=' + t : ''));
});
$('volt').oninput = e => showVoltage(e.target.value);
$('v-set').onclick = () => command('/api/v2/fan/setvoltage.json?voltage=' + (+$('volt').value).toFixed(1));
$('refresh').onclick = status;
$('clear').onclick = () => $('log').textContent = '';
status();
</script>
</body>
</html>
)rawhtml";

#endif
