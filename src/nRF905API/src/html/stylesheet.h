#ifndef __STYLESHEET_H__
#define __STYLESHEET_H__

const char HTTP_CSS_RESPONSE[] PROGMEM		= "text/css";
const char HTML_STYLESHEET_URL[] PROGMEM	= "/s/style.css";
const char STYLESHEET[] PROGMEM		= R"rawcss(
:root{color-scheme:dark;--bg:#06070b;--panel:#0e111a;--panel2:#121726;--line:#222a3c;--text:#e7eaf3;--muted:#8891a7;--accent:#ffb23e;--accent2:#4ff0d6;--bad:#ff5c7a;--r:16px;--mono:ui-monospace,SFMono-Regular,Menlo,Consolas,"Liberation Mono",monospace}
*{box-sizing:border-box}
html{background:var(--bg)}
body{margin:0;min-height:100vh;color:var(--text);font:15px/1.5 system-ui,-apple-system,"Segoe UI",Roboto,sans-serif;background:var(--bg) radial-gradient(900px 520px at 50% -180px,#1c2346 0,transparent 70%)}
body:before{content:"";position:fixed;inset:0;pointer-events:none;z-index:9;background:repeating-linear-gradient(0deg,rgba(255,255,255,.022) 0 1px,transparent 1px 3px)}
a{color:var(--accent2)}
.bar,main,footer{max-width:640px;margin:0 auto;padding-left:16px;padding-right:16px}
.bar{display:flex;align-items:center;justify-content:space-between;gap:12px;flex-wrap:wrap;padding-top:20px;padding-bottom:20px}
.brand{font:700 15px var(--mono);letter-spacing:.14em;text-transform:uppercase;color:var(--text);text-decoration:none}
.brand b{color:var(--accent);text-shadow:0 0 12px rgba(255,178,62,.7)}
nav{display:flex;gap:6px}
nav a{font:12px var(--mono);letter-spacing:.14em;text-transform:uppercase;color:var(--muted);text-decoration:none;padding:6px 12px;border:1px solid var(--line);border-radius:999px}
nav a:hover,nav a[aria-current]{color:var(--accent);border-color:rgba(255,178,62,.6)}
main{padding-bottom:40px}
footer{padding-bottom:32px;font:11px var(--mono);letter-spacing:.14em;text-transform:uppercase;color:var(--muted)}
.title{display:flex;align-items:center;gap:10px;margin:4px 0 20px;font:600 12px var(--mono);letter-spacing:.3em;text-transform:uppercase;color:var(--accent)}
.title:before{content:"";width:8px;height:8px;border-radius:50%;background:var(--accent);box-shadow:0 0 12px var(--accent)}
fieldset,.card{margin:0 0 16px;padding:18px 18px 8px;border:1px solid var(--line);border-radius:var(--r);background:linear-gradient(180deg,var(--panel2),var(--panel));box-shadow:inset 0 1px 0 rgba(255,255,255,.05),0 12px 32px rgba(0,0,0,.4)}
.card{padding-bottom:18px}
legend,.legend{padding:0 8px;font:600 11px var(--mono);letter-spacing:.22em;text-transform:uppercase;color:var(--accent2)}
.legend{padding:0}
.form-list>.form-row{display:flex;justify-content:center;flex-wrap:wrap;gap:10px;margin:18px 0}
fieldset .form-row{display:grid;grid-template-columns:1fr minmax(0,230px) 24px;align-items:center;gap:10px;margin:0 0 10px}
label{color:var(--muted);font-size:14px}
input,select{width:100%;font:14px var(--mono);color:var(--text);background:#07090f;border:1px solid var(--line);border-radius:10px;padding:10px 12px;outline:none;transition:border-color .15s,box-shadow .15s}
input:focus,select:focus{border-color:var(--accent);box-shadow:0 0 0 3px rgba(255,178,62,.18)}
input[type=radio]{width:18px;height:18px;justify-self:end;accent-color:var(--accent)}
input[type=range]{padding:0;border:0;background:none;accent-color:var(--accent)}
input[type=submit],button{width:auto;min-width:140px;cursor:pointer;font:700 13px var(--mono);letter-spacing:.16em;text-transform:uppercase;color:#140d00;background:linear-gradient(180deg,#ffc96b,var(--accent));border:0;border-radius:999px;padding:12px 22px;box-shadow:0 0 0 1px rgba(255,178,62,.45),0 8px 24px rgba(255,178,62,.22);transition:filter .15s,transform .05s}
input[type=submit]:hover,button:hover{filter:brightness(1.08)}
input[type=submit]:active,button:active{transform:translateY(1px)}
button:disabled{opacity:.45;cursor:progress}
button.ghost{min-width:0;padding:6px 14px;font-size:11px;color:var(--muted);background:none;border:1px solid var(--line);box-shadow:none}
button.ghost:hover{color:var(--accent);border-color:var(--accent)}
.message{margin:16px 0;padding:14px 16px;font-size:14px;text-align:left;background:var(--panel);border:1px solid var(--line);border-left:3px solid var(--accent2);border-radius:10px}
.icon-white{filter:invert(1)}
/* .icon-big also gets .icon-white (invert), so its ring colours are given pre-inverted */
.icon-big{width:72px;height:72px;padding:18px;border-radius:50%;background:#f5f2ea;border:1px solid #ddd5c3;box-shadow:0 0 0 6px rgba(0,77,193,.08),0 0 36px rgba(176,15,41,.2)}
.icon-password{width:20px;height:20px;cursor:pointer;opacity:.7}
.card-head{display:flex;align-items:center;justify-content:space-between;gap:12px;margin-bottom:14px}
.stats{display:grid;grid-template-columns:repeat(4,1fr);gap:10px}
.stat{padding:10px 12px;background:#07090f;border:1px solid var(--line);border-radius:12px}
.stat span{display:block;font:10px var(--mono);letter-spacing:.18em;text-transform:uppercase;color:var(--muted)}
.stat b{display:block;margin-top:2px;font:600 20px var(--mono);color:var(--text)}
.meter{height:8px;margin:14px 0 8px;background:#07090f;border:1px solid var(--line);border-radius:999px;overflow:hidden}
.meter i{display:block;width:0;height:100%;background:linear-gradient(90deg,var(--accent2),var(--accent));box-shadow:0 0 16px rgba(255,178,62,.6);transition:width .4s}
.hint{font:12px var(--mono);color:var(--muted)}
.stat b.small{font-size:14px;line-height:1.35;margin-top:4px}
.actions{display:flex;gap:6px}
.check{display:flex;align-items:center;gap:8px;font:11px var(--mono);letter-spacing:.14em;text-transform:uppercase;cursor:pointer}
.check input{width:16px;height:16px;padding:0;accent-color:var(--accent)}
.log.tall{max-height:420px;min-height:120px}
.seg{display:grid;grid-template-columns:repeat(4,1fr);gap:8px;margin-bottom:14px}
.seg button{min-width:0;padding:14px 6px;color:var(--text);background:#07090f;border:1px solid var(--line);box-shadow:none}
.seg button.on{color:#140d00;background:linear-gradient(180deg,#ffc96b,var(--accent));border-color:var(--accent);box-shadow:0 0 20px rgba(255,178,62,.35)}
.field{display:grid;grid-template-columns:1fr 120px;align-items:center;gap:12px}
output{font:600 16px var(--mono);color:var(--accent)}
.row{display:flex;align-items:center;gap:14px}
.row input{flex:1}
.log{max-height:300px;margin:0;padding:12px;overflow:auto;font:12px/1.5 var(--mono);white-space:pre-wrap;word-break:break-all;color:var(--muted);background:#05060a;border:1px solid var(--line);border-radius:10px}
.log div{padding:4px 0;border-bottom:1px dashed #171d2b}
.log .req{color:var(--accent)}
.log .ok{color:var(--accent2)}
.log .err{color:var(--bad)}
body.busy .title:before{animation:pulse .8s infinite alternate}
@keyframes pulse{to{opacity:.2}}
@media (max-width:480px){fieldset .form-row{grid-template-columns:1fr 24px}.form-label{grid-column:1/-1}fieldset .form-row:has([type=radio]) .form-label{grid-column:auto}fieldset .form-row:has([type=radio]) .form-icon{display:none}.stats{grid-template-columns:repeat(2,1fr)}.seg{grid-template-columns:repeat(2,1fr)}}
)rawcss";

void stylesheetAddHandlers(void);
void html_styleSheet(void);

#endif
