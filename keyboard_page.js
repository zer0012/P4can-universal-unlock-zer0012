(() => {
  const q = id => document.getElementById(id);
  const zh = new URLSearchParams(location.search).get('lang') === 'zh';
  const tr = (en, cn) => zh ? cn : en;
  if (zh) {
    document.documentElement.lang = 'zh-CN';
    document.title = '蓝牙键盘 · P4-CAN';
    document.querySelectorAll('[data-zh]').forEach(el => { el.textContent = el.dataset.zh; });
    q('languageLink').textContent = 'English';
    q('languageLink').href = '/keyboard';
  }
  const actions = [
    ['noa_cancel','NOA Lane Change Cancel','取消 NOA 变道'],
    ['accel_mode_toggle','Acceleration Mode Toggle','切换加速模式'],
    ['performance_mode','Performance Mode','性能模式'],
    ['research_capture_a','Research Capture A','研究抓包 A'],
    ['research_capture_b','Research Capture B','研究抓包 B'],
    ['research_capture_c','Research Capture C','研究抓包 C'],
    ['research_capture_d','Research Capture D','研究抓包 D'],
    ['research_capture_reset','Research Capture Reset','重置研究抓包'],
    ['tlssc_toggle','TLSSC Toggle','切换 TLSSC'],
    ['auto_blinker_toggle','Auto Blinker Toggle','切换自动转向灯'],
    ['left_blinker','Left Blinker','左转向灯'],
    ['right_blinker','Right Blinker','右转向灯'],
    ['battery_preheat','Battery Preheating','切换电池预热'],
    ['fsd_visualisation','FSD Visualisation','切换 FSD 可视化'],
    ['ap_right_lane_change','AP Right Lane Change','AP 向右变道'],
    ['ap_left_lane_change','AP Left Lane Change','AP 向左变道']
  ];
  for (const [code,en,cn] of actions) q('action').add(new Option(tr(en,cn),code));
  let state = null, selected = 0, baseline = 0, fetching = false, requestError = '';
  const actionLabel = code => actions.find(a => a[0] === code)?.[zh ? 2 : 1] || code;
  function keyName(value) {
    const usage = value & 255, mods = value >> 8;
    const names = {40:'Enter',41:'Esc',42:'Backspace',43:'Tab',44:'Space',
      79:'Right',80:'Left',81:'Down',82:'Up',224:'Left Ctrl',225:'Left Shift',
      226:'Left Alt',227:'Left Meta',228:'Right Ctrl',229:'Right Shift',230:'Right Alt',231:'Right Meta'};
    const base = usage >= 4 && usage <= 29 ? 'ABCDEFGHIJKLMNOPQRSTUVWXYZ'[usage-4] :
      usage >= 30 && usage <= 38 ? String(usage-29) : usage === 39 ? '0' :
      usage >= 58 && usage <= 69 ? `F${usage-57}` : names[usage] || `HID 0x${usage.toString(16).toUpperCase()}`;
    const prefix = [];
    if (usage < 224 || usage > 231) {
      if (mods & 0x11) prefix.push('Ctrl');
      if (mods & 0x22) prefix.push('Shift');
      if (mods & 0x44) prefix.push('Alt');
      if (mods & 0x88) prefix.push('Meta');
    }
    return [...prefix,base].join(' + ');
  }
  async function request(path) {
    const response = await fetch(path, {method:'POST',cache:'no-store'});
    const data = await response.json();
    if (!response.ok || !data.ok) throw Error(data.error || `HTTP ${response.status}`);
  }
  async function command(path) {
    requestError = '';
    try { await request(path); await refresh(); }
    catch (error) { requestError = error.message; q('error').textContent = requestError; }
  }
  function render(s) {
    state = s;
    q('enabled').checked = !!s.bluetoothEnabled;
    q('auto').checked = !!s.autoConnect;
    const paired = !!s.address;
    q('status').textContent = s.ready ? `${s.name || tr('Keyboard','键盘')} · ${tr('Connected','已连接')}` :
      s.connecting ? tr('Connecting…','连接中…') : s.scanning ? tr('Scanning…','扫描中…') :
      paired ? tr('Offline','离线') : tr('No keyboard paired','尚未配对');
    q('signal').textContent = s.ready ? `${s.rssi} dBm` : '—';
    q('error').textContent = requestError || s.error || '';
    q('scan').disabled = !s.bluetoothEnabled || s.scanning || s.connecting;
    q('connect').disabled = !s.bluetoothEnabled || !paired || s.ready || s.connecting;
    q('forget').disabled = !s.bluetoothEnabled || !paired;
    q('learn').disabled = !s.ready;
    q('learn').textContent = s.learning ? tr('Cancel learning','取消学习') : tr('Learn Key','学习按键');
    if (s.learning && s.lastKeySeq > baseline && s.lastKey) {
      selected = s.lastKey;
      baseline = s.lastKeySeq;
    }
    q('selectedKey').textContent = selected ? keyName(selected) : tr('No key selected','未选择按键');
    q('save').disabled = !selected || !s.ready;
    q('candidates').replaceChildren();
    if (!paired) for (const candidate of s.candidates || []) {
      const row = document.createElement('div'); row.className = 'item';
      const info = document.createElement('div'); info.textContent = candidate.name || 'BLE HID Keyboard';
      const meta = document.createElement('small'); meta.textContent = `${candidate.address} · ${candidate.rssi} dBm`;
      info.append(meta);
      const button = document.createElement('button'); button.textContent = tr('Pair','配对');
      button.onclick = () => command('/api/keyboard/pair?address=' + encodeURIComponent(candidate.address));
      row.append(info,button); q('candidates').append(row);
    }
    q('bindings').replaceChildren();
    for (const binding of s.bindings || []) {
      const row = document.createElement('div'); row.className = 'item';
      const info = document.createElement('div'); info.textContent = keyName(binding.key);
      const meta = document.createElement('small'); meta.textContent = actionLabel(binding.action); info.append(meta);
      const buttons = document.createElement('div'); buttons.className = 'controls';
      const edit = document.createElement('button'); edit.textContent = tr('Edit','编辑');
      edit.onclick = () => { selected = binding.key; q('selectedKey').textContent = keyName(selected); q('action').value = binding.action; q('save').disabled = !state.ready; };
      const remove = document.createElement('button'); remove.textContent = tr('Remove','移除');
      remove.onclick = () => command(`/api/keyboard/binding?key=${binding.key}&action=none`);
      buttons.append(edit,remove); row.append(info,buttons); q('bindings').append(row);
    }
  }
  async function refresh() {
    if (fetching) return;
    fetching = true;
    try {
      const response = await fetch('/api/keyboard/stats',{cache:'no-store'});
      if (!response.ok) throw Error(`HTTP ${response.status}`);
      render(await response.json());
    } catch (error) { q('error').textContent = error.message; }
    finally { fetching = false; }
  }
  q('enabled').onchange = event => command(event.target.checked ? '/api/keyboard/enable' : '/api/keyboard/disable');
  q('auto').onchange = event => command('/api/keyboard/auto?enabled=' + (event.target.checked ? '1' : '0'));
  q('scan').onclick = () => command('/api/keyboard/scan');
  q('connect').onclick = () => command('/api/keyboard/connect');
  q('forget').onclick = () => {
    if (confirm(tr('Forget the keyboard and all its bindings?','忘记键盘并删除全部按键绑定？'))) {
      selected = 0; command('/api/keyboard/forget');
    }
  };
  q('learn').onclick = () => {
    const enabled = !state?.learning;
    if (enabled) { selected = 0; baseline = state?.lastKeySeq || 0; }
    command('/api/keyboard/learn?enabled=' + (enabled ? '1' : '0'));
  };
  q('save').onclick = () => command(`/api/keyboard/binding?key=${selected}&action=${encodeURIComponent(q('action').value)}`);
  refresh(); setInterval(refresh,1200);
})();
