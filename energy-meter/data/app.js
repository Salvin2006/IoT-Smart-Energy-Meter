const hist = [];
const MAX = 60;

async function poll() {
  try {
    const d = await (await fetch('/api/data')).json();
    document.getElementById('v').textContent = d.voltage.toFixed(1);
    document.getElementById('i').textContent = d.current.toFixed(2);
    document.getElementById('p').textContent = d.power.toFixed(1);
    document.getElementById('pf').textContent = d.pf.toFixed(2);
    document.getElementById('s').textContent = d.apparent.toFixed(1);
    document.getElementById('e').textContent = d.energy_kwh.toFixed(4);

    const b = document.getElementById('banner');
    if (d.tripped) { b.textContent = 'OVERCURRENT TRIP: RELAY OPEN'; b.className = 'banner bad'; }
    else if (!d.relay) { b.textContent = 'RELAY OFF (manual)'; b.className = 'banner bad'; }
    else { b.textContent = 'RELAY ON: LOAD CONNECTED'; b.className = 'banner ok'; }

    hist.push(d.current);
    if (hist.length > MAX) hist.shift();
    draw(d.limit);
  } catch (e) { /* device unreachable, retry next tick */ }
}

function draw(limit) {
  const c = document.getElementById('chart'), g = c.getContext('2d');
  g.clearRect(0, 0, c.width, c.height);
  const top = Math.max(limit * 1.2, ...hist, 1);
  const y = v => c.height - (v / top) * (c.height - 10) - 5;

  g.strokeStyle = '#c62828'; g.setLineDash([6, 4]);
  g.beginPath(); g.moveTo(0, y(limit)); g.lineTo(c.width, y(limit)); g.stroke();

  g.setLineDash([]); g.strokeStyle = '#1e88e5'; g.lineWidth = 2;
  g.beginPath();
  hist.forEach((v, k) => {
    const x = (k / (MAX - 1)) * c.width;
    k ? g.lineTo(x, y(v)) : g.moveTo(x, y(v));
  });
  g.stroke();
}

function setRelay(s) { fetch('/api/relay?state=' + s, { method: 'POST' }); }
function setLimit() {
  const a = document.getElementById('limit').value;
  fetch('/api/limit?amps=' + a, { method: 'POST' });
}

setInterval(poll, 1000);
poll();