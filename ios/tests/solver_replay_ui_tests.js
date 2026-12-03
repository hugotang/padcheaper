// Offline viewer only. Run with the same Playwright installation as editor_ui_tests.js.
'use strict';
const {chromium} = require(process.env.PH_PLAYWRIGHT_MODULE || 'playwright');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const {pathToFileURL} = require('node:url');
const F = require('./solver_replay_fixture.js');
(async () => {
  const browser = await chromium.launch({channel: process.env.PH_BROWSER_CHANNEL || (process.platform === 'win32' ? 'msedge' : undefined), headless: true});
  try {
    const page = await browser.newPage({viewport: {width: 390, height: 844}}), errors = [], remote = [];
    page.on('pageerror', e => errors.push(e.message));
    await page.route(/^https?:/, route => { remote.push(route.request().url()); return route.abort(); });
    await page.goto(pathToFileURL(path.resolve('ios/tools/solver-replay/index.html')).href);
    const trace = F.trace(); trace.reason = '<img src="https://example.invalid/" onerror="window.pwned=1">';
    await page.locator('#input').fill(JSON.stringify({orbState: {searchTrace: trace, executionHistory: [F.fishing()]}}));
    await page.locator('#load').click();
    assert.equal(await page.locator('#record option').count(), 3);
    assert.equal(await page.locator('.orb').count(), 30);
    assert.match(await page.locator('#phases').innerText(), /還差 1 種；可補選項：水／木/);
    assert.equal(await page.locator('#reason img').count(), 0, 'untrusted diagnostic text is not HTML');
    assert.equal(await page.evaluate(() => window.pwned), undefined);
    assert.equal(await page.locator('#beam-rounds tr').count(), 1);
    await page.locator('#step').focus(); await page.keyboard.press('ArrowRight');
    assert.equal(await page.locator('#step').inputValue(), '1');
    assert.equal(await page.locator('.orb.current').getAttribute('data-cell'), '1');
    assert.equal(await page.locator('.orb[data-cell="0"] b').textContent(), '水');
    for (const [width, height] of [[320, 700], [390, 390], [430, 932], [768, 1024], [844, 390]]) {
      await page.setViewportSize({width, height});
      assert.equal(await page.evaluate(() => document.documentElement.scrollWidth <= innerWidth), true, 'viewport width ' + width);
    }
    await page.locator('#record').selectOption('1');
    assert.match(await page.locator('#beam-note').innerText(), /沒有可用/);
    assert.equal(await page.locator('#beam-rounds tr').count(), 0, 'candidate switches clear old diagnostics');
    assert.equal(await page.locator('#phases .phase').count(), 0);
    await page.locator('#record').selectOption('2');
    assert.equal(await page.locator('.orb').count(), 42);
    await page.locator('#next').click(); await page.locator('#next').click();
    assert.equal(await page.locator('.orb.current').getAttribute('data-cell'), '34');
    assert.equal(await page.locator('.orb[data-cell="41"]').getAttribute('class'), 'orb visited spinner');
    assert.match(await page.locator('#release').innerText(), /是/);
    fs.mkdirSync('build/editor-browser', {recursive: true});
    await page.setViewportSize({width: 320, height: 700});
    await page.screenshot({path: 'build/editor-browser/solver-replay-320.png', fullPage: true});
    await page.locator('#input').fill('{bad'); await page.locator('#load').click();
    assert.equal(await page.locator('#workspace').isVisible(), false, 'bad import removes stale results');
    assert.equal(await page.locator('#error').isVisible(), true);
    await page.locator('#file').setInputFiles({name: 'trace.json', mimeType: 'application/json', buffer: Buffer.from(JSON.stringify(F.trace()))});
    await page.waitForFunction(() => !document.getElementById('workspace').hidden);
    await page.locator('#clear').click();
    assert.equal(await page.locator('#workspace').isVisible(), false);
    assert.equal(await page.locator('#input').inputValue(), '');
    assert.deepEqual(remote, [], 'viewer makes no HTTP requests'); assert.deepEqual(errors, []);
  } finally { await browser.close(); }
  console.log('solver replay browser checks passed');
})().catch(error => { console.error(error); process.exitCode = 1; });
