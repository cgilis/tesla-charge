(function () {
  // De twee regels van de scheduler zelf (zijn js_url), daarna de aanvulling.
  addEventListener('error', e => { if (e.target.src?.endsWith('/0.js')) setTimeout(() => location.reload(), 1e3) }, true);
  setTimeout(() => { if (!document.title) location.reload() }, 9e3);

  // Koffieknop weg.
  const st = document.createElement('style');
  st.textContent = 'a[href*="buymeacoffee"]{display:none!important}';
  document.head.appendChild(st);

  // "What's new" bij een update wijst naar deze repo, niet naar de originele scheduler.
  const REPO = '__REPO_URL__';
  setInterval(() => {
    document.querySelectorAll('#update-card a[href*="/releases"]').forEach(a => { a.href = REPO + '/releases' });
  }, 2000);

  const u = (d, n) => '/' + d + '/' + encodeURIComponent(n);
  const P = u('number', 'Max piek'), A = u('sensor', 'Huis afname'),
        I = u('text', 'HomeWizard IP'), Z = u('button', 'Zoek HomeWizard');

  const t = setInterval(() => {
    const s = document.getElementById('settings-card');
    if (!s || document.getElementById('p1-card')) return;
    clearInterval(t);
    const c = document.createElement('section');
    c.id = 'p1-card'; c.className = 'card';
    c.innerHTML =
      '<div class="title">P1 meter</div>' +
      '<label class="row"><span>Max peak, home and car (kW)</span><input id="p1-peak" inputmode="decimal" placeholder="5.0"></label>' +
      '<label class="row"><span>HomeWizard IP</span><input id="p1-ip" inputmode="decimal" placeholder="searching"></label>' +
      '<div class="row"><span>From the grid now</span><strong id="p1-grid">-</strong></div>' +
      '<p id="p1-note" class="note"></p>' +
      '<button id="p1-save" class="primary">Save</button>' +
      '<button id="p1-find">Find HomeWizard</button>';
    s.parentNode.insertBefore(c, s);
    const k = document.getElementById('p1-peak'), ip = document.getElementById('p1-ip'),
          g = document.getElementById('p1-grid'), n = document.getElementById('p1-note');
    const get = x => fetch(x).then(r => r.json());
    const load = () => {
      get(P).then(j => { if (document.activeElement !== k) k.value = j.value }).catch(() => {});
      get(I).then(j => { if (document.activeElement !== ip) ip.value = j.value || '' }).catch(() => {});
      get(A).then(j => { const v = parseFloat(j.value); g.textContent = isNaN(v) ? 'only while charging' : v.toFixed(2) + ' kW' }).catch(() => {});
    };
    load(); setInterval(load, 10000);
    const post = x => fetch(x, { method: 'POST', body: '' }).then(r => { if (!r.ok) throw 0 });
    document.getElementById('p1-save').onclick = () => {
      const v = parseFloat(String(k.value).replace(',', '.')), a = String(ip.value).trim();
      if (!(v >= 2.5 && v <= 25)) { n.textContent = 'Choose a peak between 2.5 and 25 kW'; return }
      if (a && !/^\d{1,3}(\.\d{1,3}){3}$/.test(a)) { n.textContent = 'The IP looks like 192.168.1.50'; return }
      post(P + '/set?value=' + v).then(() => post(I + '/set?value=' + encodeURIComponent(a)))
        .then(() => { n.textContent = 'Saved' }).catch(() => { n.textContent = 'Could not save' });
    };
    document.getElementById('p1-find').onclick = () => {
      n.textContent = 'Searching the network...';
      post(Z + '/press').then(() => setTimeout(() => { load(); n.textContent = '' }, 6000))
        .catch(() => { n.textContent = 'Could not search' });
    };
  }, 300);
})();
