// Run with Node and Playwright. Set PLAYWRIGHT_CHROMIUM_EXECUTABLE for a local browser.
const assert = require('node:assert/strict');
const {readFileSync} = require('node:fs');
const {resolve} = require('node:path');
const {pathToFileURL} = require('node:url');
const {chromium} = require('playwright');

const root = resolve(__dirname, '..');
const dashboards = [
  ['dashboard_source.html', 'dashboard_demo.html', 'Live', 'No sample', 'Expired', 'Telemetry unavailable'],
  ['zh-CN/dashboard_source.zh-CN.html', 'zh-CN/dashboard_demo.zh-CN.html', '实时', '未收到', '已过期', '遥测接口不可用'],
];

(async () => {
  const browser = await chromium.launch({
    headless: true,
    executablePath: process.env.PLAYWRIGHT_CHROMIUM_EXECUTABLE || chromium.executablePath(),
  });
  try {
    for (const [source, demo, live, missing, expired, unavailable] of dashboards) {
      const page = await browser.newPage({viewport: {width: 320, height: 840}});
      const failures = [];
      page.on('pageerror', error => failures.push(error.message));
      await page.route('https://**/*', route => route.abort());
      await page.goto(pathToFileURL(resolve(root, demo)).href);
      await page.waitForFunction('universalBootReady');
      const pageSelector = 'main[data-page="telemetry"]';
      const nav = page.locator('#bottomNav button[data-page="telemetry"]');
      const view = page.locator(pageSelector);
      const status = page.locator('#telemetryStatus');
      const row = key => view.locator('[data-signal="' + key + '"]');
      const countRequests = () => page.evaluate(() =>
        window.__t2DemoRequests.filter(request => request.path === '/api/telemetry').length
      );
      assert.equal(await countRequests(), 0, 'Home must not poll telemetry');
      await nav.click();
      await row('speed').filter({hasText: live}).waitFor();
      assert.equal(await row('speed').locator('.telemetryReading').textContent(), '0.00 km/h');
      assert.equal(await row('frontStator').locator('.telemetryState').textContent(), missing);
      assert.equal(await row('frontStator').locator('.telemetryReading').textContent(), '—');
      assert.equal(await view.locator('.telemetryRow').count(), 129);
      assert.equal(await row('BMS_packCurrent').locator('.telemetryReading').textContent(), '0.0 A');
      assert.equal(await row('lastCellPage').locator('.telemetryReading').textContent(), '35');
      await view.locator('.telemetryDetails').filter({has: page.locator('#telemetryCellGrid')}).locator('summary').click();
      const bricks = view.locator('#telemetryCellGrid .telemetryBrick');
      const moduleLayout = view.locator('#telemetryModuleLayout');
      const lastCellPage = row('lastCellPage').locator('.telemetryReading');
      assert.equal(await moduleLayout.inputValue(), '108-lfp');
      assert.equal(await bricks.count(), 108);
      assert.equal(await bricks.nth(107).locator('small').textContent(), '#108');
      assert.equal(await bricks.nth(107).locator('span').textContent(), '3.9010 V');
      await moduleLayout.selectOption('106-lfp');
      await bricks.nth(106).waitFor({state: 'detached'});
      assert.equal(await bricks.count(), 106);
      await moduleLayout.selectOption('96-lr');
      await lastCellPage.filter({hasText: /^31$/}).waitFor();
      assert.equal(await bricks.count(), 96);
      assert.equal(await bricks.nth(0).locator('span').textContent(), '3.8960 V');
      assert.equal(await bricks.nth(17).locator('span').textContent(), '—');
      const moduleTable = view.locator('#telemetryModuleTable');
      const moduleRanges = () => moduleTable.locator('tbody th small').allTextContents();
      assert.deepEqual(await moduleLayout.locator('option').evaluateAll(options => options.map(option => option.value)),
        ['106-lfp', '108-lfp', '96-lr', '96-sr']);
      const moduleValues = () => moduleTable.locator('tbody tr').evaluateAll(rows =>
        rows.map(row => [...row.querySelectorAll('td')].map(cell => cell.textContent))
      );
      assert(await view.locator('.telemetryDetails:has(#telemetryCellGrid) + .telemetryModules').isVisible());
      assert.deepEqual((await moduleValues()).map(row => row[0]), ['22 / 23', '25 / 25', '25 / 25', '23 / 23']);
      assert.equal(await bricks.nth(17).getAttribute('data-deviation'), null);
      assert.equal(await bricks.nth(94).evaluate(tile => tile.style.getPropertyValue('--brick-hue')), '0.00');

      // Check the shipped source uses the same signal rows and client as the demo.
      const shipped = readFileSync(resolve(root, source), 'utf8').replace(/\r\n/g, '\n');
      const simulated = readFileSync(resolve(root, demo), 'utf8').replace(/\r\n/g, '\n');
      const rows = html => [...html.matchAll(/data-signal="(\w+)"[^>]+/g)].map(match => match[0]);
      assert.deepEqual(rows(shipped), rows(simulated));
      const client = html => html.slice(html.indexOf('const telemetryPage='), html.indexOf('const pollLast='));
      assert.equal(client(shipped), client(simulated));
      const api = readFileSync(resolve(root, 'web_api.h'), 'utf8');
      const fields = readFileSync(resolve(root, 'telemetry_signals_pure.h'), 'utf8');
      const apiSignals = [...api.matchAll(/writeTelemetrySignal\(json, "(\w+)"/g),
        ...api.matchAll(/writeDerivedTelemetry\(json, snapshot, "(\w+)"/g),
        ...api.matchAll(/writeTelemetryDisplayValue\(json, "(\w+)"/g),
        ...fields.matchAll(/^  \{"(\w+)", [^\r\n]+, false\},$/gm)].map(match => match[1]);
      assert.deepEqual(apiSignals.sort(), [...shipped.matchAll(/data-signal="(\w+)"/g)].map(match => match[1]).sort());

      // Simulate a stale frame and then a failed request through the actual page client.
      await page.evaluate(() => {
        window.telemetryDemoFetch = window.fetch;
        window.telemetryTestResponse = {
          signals: {speed: {value: null, ageMs: 3000}},
          cells: [3.9, 3.91, 3.89, 3.93, 3.87, null],
        };
        window.fetch = (url, options) => url === '/api/telemetry'
          ? Promise.resolve(new Response(JSON.stringify(window.telemetryTestResponse), {
              status: window.telemetryTestResponse ? 200 : 503,
            }))
          : window.telemetryDemoFetch(url, options);
      });
      await row('speed').filter({hasText: expired + ' · 3 s'}).waitFor();
      assert.equal(await row('speed').locator('.telemetryReading').textContent(), '—');
      assert.equal(await bricks.count(), 96);
      const lastBrick = bricks.nth(107);
      await moduleLayout.selectOption('108-lfp');
      assert.equal(await lastBrick.locator('small').textContent(), '#108');
      assert.equal(await lastBrick.locator('span').textContent(), '—');
      assert.equal(await lastBrick.getAttribute('data-deviation'), null);
      assert.match(await view.locator('#telemetryCellMeta').textContent(), /^5 \/ 108 /);
      await moduleLayout.selectOption('96-lr');
      assert.equal(await bricks.count(), 96);
      const legend = view.locator('.telemetryCellLegend [data-deviation]');
      const backgrounds = locator => locator.evaluateAll(nodes => nodes.map(node => getComputedStyle(node).backgroundColor));
      for (const mode of ['light', 'dark']) {
        await page.evaluate(mode => window.p4Theme.setMode(mode), mode);
        const [green, yellow, red] = await backgrounds(legend);
        assert.equal(new Set([green, yellow, red]).size, 3);
        const colors = await backgrounds(bricks);
        assert.deepEqual(colors.slice(0, 5), [green, yellow, yellow, red, red]);
        assert(![green, yellow, red].includes(colors[5]), 'Missing bricks must stay neutral');
      }
      assert.match(await bricks.nth(2).getAttribute('title'), /10\.0 mV$/);
      await page.evaluate(() => {window.telemetryTestResponse.cells = [3.9, null, null, null, null, null];});
      await page.waitForFunction(() => !document.querySelector('#telemetryCellGrid [data-deviation]'));
      assert.equal(await bricks.first().locator('span').textContent(), '3.9000 V');
      assert.equal(await bricks.first().getAttribute('title'), null);
      assert.deepEqual((await moduleValues())[0], ['1 / 23', '3.9000', '3.9000', '—']);
      await page.evaluate(() => {
        const cells = Array(96).fill(null);
        cells[0] = cells[22] = 3.9;
        cells[23] = 3.95;
        cells[47] = 4;
        cells[48] = 3.88;
        cells[72] = 3.97;
        cells[73] = 3.92;
        cells[95] = 3.93;
        window.telemetryTestResponse.cells = cells;
      });
      await bricks.nth(95).locator('span').filter({hasText: '3.9300 V'}).waitFor();
      assert.deepEqual(await moduleValues(), [
        ['2 / 23', '3.9000', '3.9000', '0.0'],
        ['2 / 25', '3.9500', '4.0000', '50.0'],
        ['2 / 25', '3.8800', '3.9700', '90.0'],
        ['2 / 23', '3.9200', '3.9300', '10.0'],
      ]);
      await moduleLayout.selectOption('96-sr');
      assert.deepEqual(await moduleRanges(), ['#1–24', '#25–48', '#49–72', '#73–96']);
      assert.deepEqual(await moduleValues(), [
        ['3 / 24', '3.9000', '3.9500', '50.0'],
        ['1 / 24', '4.0000', '4.0000', '—'],
        ['1 / 24', '3.8800', '3.8800', '—'],
        ['3 / 24', '3.9200', '3.9700', '50.0'],
      ]);
      await page.evaluate(() => {window.telemetryTestResponse.cells = Array.from({length: 106}, (_, i) => 3.8 + i / 1000);});
      await bricks.nth(105).waitFor();
      assert(await moduleTable.isHidden());
      assert.match(await view.locator('#telemetryModuleNote').textContent(), /#106.*#96/);
      await moduleLayout.selectOption('106-lfp');
      assert(await moduleTable.isVisible());
      assert.deepEqual(await moduleRanges(), ['#1–25', '#26–53', '#54–81', '#82–106']);
      assert.deepEqual(await moduleValues(), [
        ['25 / 25', '3.8000', '3.8240', '24.0'],
        ['28 / 28', '3.8250', '3.8520', '27.0'],
        ['28 / 28', '3.8530', '3.8800', '27.0'],
        ['25 / 25', '3.8810', '3.9050', '24.0'],
      ]);
      await page.evaluate(() => {window.telemetryTestResponse.cells.push(3.906, 3.907);});
      await bricks.nth(107).waitFor();
      assert(await moduleTable.isHidden());
      await moduleLayout.selectOption('108-lfp');
      assert.equal(await bricks.count(), 108);
      assert.equal(await bricks.nth(107).locator('span').textContent(), '3.9070 V');
      assert.deepEqual(await moduleRanges(), ['#1–26', '#27–54', '#55–82', '#83–108']);
      assert.deepEqual(await moduleValues(), [
        ['26 / 26', '3.8000', '3.8250', '25.0'],
        ['28 / 28', '3.8260', '3.8530', '27.0'],
        ['28 / 28', '3.8540', '3.8810', '27.0'],
        ['26 / 26', '3.8820', '3.9070', '25.0'],
      ]);
      assert.equal(await page.evaluate(() => localStorage.getItem('p4canTelemetryModuleLayout')), '108-lfp');
      await page.evaluate(() => {delete window.telemetryTestResponse.cells;});
      await bricks.first().waitFor({state: 'detached'});
      assert.equal(await bricks.count(), 0, 'A response without cell data must clear old voltages');
      assert.deepEqual(await moduleValues(), [26, 28, 28, 26].map(size => ['0 / '+size, '—', '—', '—']));
      assert(await moduleTable.isVisible());
      await page.evaluate(() => {window.telemetryTestResponse = null;});
      await status.filter({hasText: unavailable}).waitFor();
      assert.equal(await row('speed').locator('.telemetryState').textContent(), unavailable);
      await page.evaluate(() => {window.fetch = window.telemetryDemoFetch;});
      await row('speed').filter({hasText: live}).waitFor();

      await view.locator('.telemetryCatalog summary').click();
      for (const width of [320, 390, 768]) {
        await page.setViewportSize({width, height: 840});
        for (const mode of ['light', 'dark']) {
          await page.evaluate(mode => window.p4Theme.setMode(mode), mode);
          assert.equal(await page.locator('html').getAttribute('data-theme'), mode);
          assert(await view.evaluate(node => node.scrollWidth <= node.clientWidth));
          assert(await page.locator('#bottomNav').evaluate(node => node.scrollWidth <= node.clientWidth));
        }
      }
      await page.locator('#bottomNav button[data-page="home"]').click();
      const afterExit = await countRequests();
      await page.waitForTimeout(1250);
      assert.equal(await countRequests(), afterExit, 'Leaving telemetry must stop its polling');
      await page.reload();
      await page.waitForFunction('universalBootReady');
      await nav.click();
      await row('speed').filter({hasText: live}).waitFor();
      assert.equal(await moduleLayout.inputValue(), '108-lfp');
      assert.equal(await bricks.count(), 108);
      assert.equal(await bricks.nth(107).locator('span').textContent(), '3.9010 V');
      assert.deepEqual(failures, []);
      await page.close();
    }
  } finally {
    await browser.close();
  }
  console.log('PASS: bilingual telemetry navigation, data states, brick deviation colors, module spreads, GET polling, and responsive light/dark layouts');
})().catch(error => {console.error(error); process.exitCode = 1;});
