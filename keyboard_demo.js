// Browser-only keyboard simulation. This file is never embedded in firmware.
(() => {
  const zh = new URLSearchParams(location.search).get('lang') === 'zh';
  const sample = {address:'C1:42:8A:6B:30:19',name:'Demo BLE HID Keyboard',rssi:-48};
  const state = {
    bluetoothEnabled:true, autoConnect:true, scanning:false, connecting:false,
    connected:false, ready:false, learning:false, address:'', name:'', error:'',
    rssi:0, lastKey:0, lastKeySeq:0, eventCount:0, candidates:[], bindings:[]
  };
  const tr = (en, cn) => zh ? cn : en;
  const reply = (data, status = 200) => new Response(JSON.stringify(data), {
    status, headers:{'Content-Type':'application/json'}
  });
  const fail = message => reply({ok:false,error:message},400);
  const snapshot = () => JSON.parse(JSON.stringify(state));
  let pending = 0;
  function cancelPending() { ++pending; state.scanning = false; state.connecting = false; }
  function connect() {
    const token = ++pending;
    state.connecting = true; state.ready = false;
    setTimeout(() => {
      if (token !== pending || !state.bluetoothEnabled || !state.address) return;
      state.connecting = false; state.connected = true; state.ready = true;
      state.rssi = sample.rssi;
    }, 450);
  }
  const originalFetch = window.fetch.bind(window);
  window.fetch = (input, options = {}) => {
    const url = new URL(input instanceof Request ? input.url : String(input), location.href);
    if (!url.pathname.startsWith('/api/keyboard/')) return originalFetch(input, options);
    const endpoint = url.pathname.slice('/api/keyboard/'.length);
    if (endpoint === 'stats') return Promise.resolve(reply(snapshot()));
    if (options.method !== 'POST') return Promise.resolve(fail('POST required'));
    switch (endpoint) {
      case 'enable': state.bluetoothEnabled = true; break;
      case 'disable':
        cancelPending(); state.bluetoothEnabled = false; state.connected = false;
        state.ready = false; state.learning = false; state.candidates = []; break;
      case 'auto': state.autoConnect = url.searchParams.get('enabled') === '1'; break;
      case 'scan': {
        if (!state.bluetoothEnabled || state.address) return Promise.resolve(fail(tr('Disconnect the paired keyboard first.','请先忘记已配对的键盘。')));
        const token = ++pending; state.scanning = true; state.candidates = [];
        setTimeout(() => {
          if (token !== pending || !state.bluetoothEnabled) return;
          state.scanning = false; state.candidates = [sample];
        }, 400);
        break;
      }
      case 'pair':
        if (!state.bluetoothEnabled || url.searchParams.get('address') !== sample.address || !state.candidates.length)
          return Promise.resolve(fail(tr('Keyboard not found.','未找到键盘。')));
        state.address = sample.address; state.name = sample.name;
        state.candidates = []; connect(); break;
      case 'connect':
        if (!state.bluetoothEnabled || !state.address) return Promise.resolve(fail(tr('No paired keyboard.','没有已配对的键盘。')));
        connect(); break;
      case 'forget':
        cancelPending(); state.address = ''; state.name = ''; state.connected = false;
        state.ready = false; state.learning = false; state.rssi = 0;
        state.lastKey = 0; state.bindings = []; state.candidates = []; break;
      case 'learn':
        if (!state.ready) return Promise.resolve(fail(tr('Connect the keyboard first.','请先连接键盘。')));
        state.learning = url.searchParams.get('enabled') === '1'; break;
      case 'binding': {
        if (!state.ready) return Promise.resolve(fail(tr('Connect the keyboard first.','请先连接键盘。')));
        const key = Number(url.searchParams.get('key'));
        const action = url.searchParams.get('action');
        if (!Number.isInteger(key) || key < 1 || key > 65535) return Promise.resolve(fail(tr('Select a key.','请选择按键。')));
        state.bindings = state.bindings.filter(item => item.key !== key);
        if (action !== 'none') state.bindings.push({key,action});
        break;
      }
      default: return Promise.resolve(fail('Unknown keyboard endpoint'));
    }
    return Promise.resolve(reply({ok:true}));
  };
  function usageFor(code) {
    if (/^Key[A-Z]$/.test(code)) return code.charCodeAt(3) - 61;
    if (/^Digit[0-9]$/.test(code)) return code === 'Digit0' ? 39 : Number(code[5]) + 29;
    if (/^F([1-9]|1[0-2])$/.test(code)) return Number(code.slice(1)) + 57;
    return {Enter:40,Escape:41,Backspace:42,Tab:43,Space:44,
      ArrowRight:79,ArrowLeft:80,ArrowDown:81,ArrowUp:82,
      ControlLeft:224,ShiftLeft:225,AltLeft:226,MetaLeft:227,
      ControlRight:228,ShiftRight:229,AltRight:230,MetaRight:231}[code] || 0;
  }
  window.addEventListener('keydown', event => {
    if (!state.learning || !state.ready || event.repeat) return;
    const usage = usageFor(event.code);
    if (!usage) return;
    event.preventDefault();
    const mods = (event.ctrlKey ? 0x11 : 0) | (event.shiftKey ? 0x22 : 0) |
      (event.altKey ? 0x44 : 0) | (event.metaKey ? 0x88 : 0);
    state.lastKey = usage | (mods << 8);
    state.lastKeySeq++; state.eventCount++;
  }, true);
  document.addEventListener('DOMContentLoaded', () => {
    document.querySelector('header a').href = zh ? 'zh-CN/dashboard_demo.zh-CN.html' : 'dashboard_demo.html';
    document.getElementById('languageLink').href = zh ? 'keyboard_demo.html' : 'keyboard_demo.html?lang=zh';
  });
})();
