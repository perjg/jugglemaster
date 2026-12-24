import { expect, test, type Page } from '@playwright/test';

const app = 'http://localhost:5180/';
const button = (page: Page, name: string) => page.getByRole('button', { name, exact: true });
const editBar = async (page: Page) => {
  await button(page, 'More').click();
  await button(page, 'Edit quick bar').click();
};

for (const width of [1024, 360]) {
  test(`notation help keeps the open editor and draft at ${width}px`, async ({ page }) => {
    await page.setViewportSize({ width, height: 680 });
    await page.goto(app + '?pattern=531');
    await button(page, 'Menu').click();
    const field = page.getByLabel('Enter Siteswap', { exact: true });
    await field.fill('J2:96');
    const open = button(page, 'Siteswap notation');
    await open.click();
    const guide = page.getByRole('dialog', { name: 'Siteswap notation' });
    await expect(guide).toBeVisible();
    await expect(guide.locator('dt')).toHaveCount(14);
    for (const example of ['J2:966', 'J3:8', '3p 3', '3r!', '<3p 3 3|3p 3 3>']) {
      await expect(guide.getByText(example, { exact: true })).toHaveCount(1);
    }
    expect(await guide.evaluate(el => el.scrollWidth <= el.clientWidth)).toBe(true);
    await page.keyboard.press('Escape');
    await expect(guide).toHaveCount(0);
    await expect(field).toHaveValue('J2:96');
    await open.click();
    await guide.getByRole('button', { name: 'Close' }).click();
    await expect(field).toHaveValue('J2:96');
    await open.click();
    await expect(guide).toBeVisible();
    await page.mouse.click(6, 60);
    await expect(guide).toHaveCount(0);
    await expect(field).toHaveValue('J2:96');
    await expect(page).toHaveURL(/pattern=531/);
  });
}

test('the passing example opens as two jugglers with six objects', async ({ page }) => {
  await page.goto(app);
  await button(page, 'Menu').click();
  const field = page.getByLabel('Enter Siteswap', { exact: true });
  await field.fill('3p 3');
  await field.press('Enter');
  await expect.poll(() => page.evaluate(() => window.Module._jm_get_juggler_count())).toBe(2);
  expect(await page.evaluate(() => window.Module.ccall('jm_get_object_count', 'number', ['string'], ['3p 3']))).toBe(6);
});

test('Settings opens its tab from More or the pinned bar', async ({ page }) => {
  await page.goto(app);
  await expect(button(page, 'More')).toBeVisible();
  const settings = button(page, 'Settings');
  await expect(settings).toHaveCount(0);
  await button(page, 'More').click();
  await settings.click();
  const tab = page.getByRole('tab', { name: 'Settings' });
  await expect(tab).toHaveAttribute('aria-selected', 'true');
  await page.keyboard.press('Escape');
  await editBar(page);
  await settings.click();
  await page.reload();
  await settings.click();
  await expect(tab).toHaveAttribute('aria-selected', 'true');
});

for (const engine of ['jm', 'js']) {
  test(`toggle hands while paused and restore from a link in ${engine}`, async ({ page }) => {
    test.slow();
    const url = app + '?pattern=3&mode=3d&engine=' + engine;
    const hands = () => page.evaluate(() => window.Module._jm_get_hands());
    await page.goto(url);
    await button(page, 'Pause or play').click();
    await expect(button(page, 'Play')).toBeVisible();
    expect(await hands()).toBe(0);
    await button(page, 'More').click();
    await button(page, 'Settings').click();
    await page.getByRole('switch', { name: 'Hands' }).click();
    await expect.poll(hands).toBe(1);
    await expect(page).toHaveURL(/hands=1/);
    await page.keyboard.press('Escape');
    await expect(button(page, 'Play')).toBeVisible();
    await page.goto(url);
    await expect(button(page, 'More')).toBeVisible();
    expect(await hands()).toBe(1);
    await page.goto(url + '&hands=0');
    await expect(button(page, 'More')).toBeVisible();
    expect(await hands()).toBe(0);
  });
}

test('drag across several rows, reload and reset the quick bar', async ({ page }) => {
  test.slow();
  await page.goto(app);
  await expect(button(page, 'Next category')).toBeVisible();
  await expect(button(page, 'Pause or play')).toBeVisible();
  await editBar(page);
  const order = () => page.locator('[data-pin]').evaluateAll(rows => rows.map(r => r.getAttribute('data-pin')));
  const defaults = ['category', 'pattern', 'pause', 'speed', 'objects', 'scene', 'view', 'share'];
  expect(await order()).toEqual(defaults);
  const handle = page.getByRole('slider', { name: 'Move Category' });
  await expect(page.locator('[data-pin="category"] button')).toHaveCount(1);
  const start = await handle.boundingBox();
  const end = await page.locator('[data-pin="speed"]').boundingBox();
  await page.mouse.move(start!.x + 8, start!.y + 8);
  await page.mouse.down();
  await page.mouse.move(start!.x + 8, end!.y + end!.height / 2, { steps: 18 });
  await page.mouse.up();
  await expect.poll(order).toEqual(['pattern', 'pause', 'speed', 'category', ...defaults.slice(4)]);
  await page.reload();
  await expect(button(page, 'Next category')).toBeVisible();
  await editBar(page);
  expect((await order())[3]).toBe('category');
  await handle.focus();
  await page.keyboard.press('ArrowUp');
  expect((await order())[2]).toBe('category');
  await expect(handle).toBeFocused();
  await expect(handle).toHaveAttribute('aria-valuetext', 'Position 3 of 8');
  await page.keyboard.press('ArrowDown');
  await expect(handle).toBeFocused();
  expect((await order())[3]).toBe('category');
  await page.keyboard.press('Home');
  await page.keyboard.press('ArrowUp');
  expect(await order()).toEqual(defaults);
  await page.keyboard.press('End');
  await page.keyboard.press('ArrowDown');
  await expect(handle).toBeFocused();
  expect((await order())[7]).toBe('category');
  await button(page, 'Reset to defaults').click();
  expect(await order()).toEqual(defaults);
});

test('B stars an unlisted pattern and copying preserves its notation', async ({ page, context }) => {
  await context.grantPermissions(['clipboard-read', 'clipboard-write']);
  await page.goto(app + '?pattern=3r!&engine=js');
  await expect(button(page, 'Share')).toBeEnabled();
  await page.keyboard.press('b');
  const stars = () => page.evaluate(() => JSON.parse(localStorage.getItem('jm_recent_siteswaps') ?? '[]'));
  await expect.poll(stars).toContainEqual(expect.objectContaining({ site: '3r!', favorite: true }));
  await page.keyboard.press('b');
  await expect.poll(stars).toContainEqual(expect.objectContaining({ site: '3r!', favorite: false }));
  await button(page, 'Share').click();
  await button(page, 'Copy siteswap').click();
  await expect.poll(() => page.evaluate(() => navigator.clipboard.readText())).toBe('3r!');
});

test('an eleventh favourite keeps every star and ten other recent entries', async ({ page }) => {
  const items = ['3', '441', '531', '4', '5', '6', '7', '8', '9', '51', '423', '42', '5551', '744', '633', '753', '97531', '330', '300', '645']
    .map((site, i) => ({ site, style: 'Normal', favorite: i < 10 }));
  await page.addInitScript(items => {
    if (!localStorage.getItem('jm_recent_siteswaps')) localStorage.setItem('jm_recent_siteswaps', JSON.stringify(items));
  }, items);
  await page.goto(app + '?pattern=3r!&engine=js');
  await expect(button(page, 'Share')).toBeEnabled();
  const saved = () => page.evaluate(() => JSON.parse(localStorage.getItem('jm_recent_siteswaps')!));
  await page.keyboard.press('b');
  await expect.poll(saved).toEqual([expect.objectContaining({ site: '3r!', favorite: true }), ...items]);
  await page.reload();
  await expect(button(page, 'Share')).toBeEnabled();
  await page.keyboard.press('b');
  await expect.poll(saved).toEqual([
    ...items.slice(0, 10), expect.objectContaining({ site: '3r!', favorite: false }), ...items.slice(10, -1),
  ]);
});

test('shuffle plays only starred siteswaps and preserves the list', async ({ page }) => {
  const items = ['531', '441', '3'].map(site => ({ site, style: 'Normal', favorite: site !== '3' }));
  await page.addInitScript(items => localStorage.setItem('jm_recent_siteswaps', JSON.stringify(items)), items);
  await page.goto(app + '?pattern=441');
  await expect(button(page, 'More')).toBeVisible();
  await page.keyboard.press('s');
  await button(page, 'Shuffle favourites').click();
  await expect(page).toHaveURL(/pattern=531/);
  await page.keyboard.press('r');
  await expect(page).toHaveURL(/pattern=441/);
  expect(await page.evaluate(() => JSON.parse(localStorage.getItem('jm_recent_siteswaps')!))).toEqual(items);
});

for (const mode of ['ladder', 'causal']) {
  test(`pause, advance to a stationary throw and resume on the ${mode} diagram`, async ({ page }) => {
    test.slow();
    const vertical = mode === 'causal';
    await page.goto(app + `?pattern=531&diagram=${mode}&dside=${vertical ? 'right' : 'bottom'}`);
    const strip = page.getByTestId('diagram-strip');
    const hint = page.getByText('Tap a throw to advance to it.');
    const play = button(page, 'Play');
    const time = () => page.evaluate(() => window.Module._jm_get_diagram_time());
    await expect(strip).toBeVisible();
    await expect(hint).toHaveCount(0);
    await strip.click();
    await expect(hint).toBeVisible();
    await expect(play).toBeVisible();
    const start = await time();
    const pick = await strip.evaluate(async (element, { mode, vertical }) => {
      const { coreJson } = await import('/src/lib/core.ts');
      const m = window.Module;
      const now = m._jm_get_diagram_time();
      const [w, h] = [element.clientWidth, element.clientHeight];
      const layout = coreJson('jm_layout_diagram', mode, m.ccall('jm_get_diagram', 'string', [], []),
        'null', now, vertical ? h : w, vertical ? w : h);
      const node = layout.nodes.find((n: { time: number }) => n.time > now + 2);
      return { position: vertical ? { x: node.at.y, y: node.at.x } : node.at, time: node.time };
    }, { mode, vertical });
    expect(await time()).toBe(start);
    await strip.click({ position: pick.position });
    await expect.poll(() => page.evaluate(() => window.Module._jm_get_stepping())).toBe(0);
    const stopped = await time();
    expect(Math.abs(stopped - pick.time % 6)).toBeLessThan(0.3);
    await expect(play).toBeVisible();
    await strip.click({ position: { x: 3, y: 3 } });
    await expect(play).toHaveCount(0);
    await expect(hint).toHaveCount(0);
    await expect.poll(time).not.toBe(stopped);
    await page.reload();
    await expect(strip).toBeVisible();
    await strip.click();
    await expect(play).toBeVisible();
    await expect(hint).toHaveCount(0);
    await play.click();
    await expect(play).toHaveCount(0);
  });
}

const playingName = (page: Page) => page.evaluate(() => {
  const w = window as unknown as { __JMWASM_LOADED__?: boolean; Module: { ccall: (...args: unknown[]) => unknown } };
  return w.__JMWASM_LOADED__ ? w.Module.ccall('jm_get_pattern_name', 'string', [], []) as string : undefined;
});
const params = (page: Page) => new URL(page.url()).searchParams;

for (const query of ['', '?fbclid=x']) {
  test(`a link without settings (${query || 'no query'}) opens one random pattern and names it`, async ({ page }) => {
    await page.goto(app + query);
    await expect.poll(() => params(page).get('lib')).toBe('1');
    const search = new URL(page.url()).search;
    expect(params(page).get('random')).toBeNull();
    expect(params(page).get('fbclid')).toBeNull();
    const name = params(page).get('name') ?? params(page).get('pattern');
    await expect.poll(() => playingName(page)).toBe(name);
    await page.reload();
    await expect.poll(() => playingName(page)).toBe(name);
    await page.waitForTimeout(1000);
    expect(await playingName(page)).toBe(name);
    expect(new URL(page.url()).search).toBe(search);
  });
}

test('a link to 3 Cascade or with only a setting keeps the default pattern', async ({ page }) => {
  for (const query of ['?pattern=3', '?stage=night']) {
    await page.goto(app + query);
    await expect.poll(() => playingName(page)).toBe('3 Cascade');
    await page.waitForTimeout(1000);
    expect(await playingName(page)).toBe('3 Cascade');
    expect(params(page).get('lib')).toBeNull();
    await page.evaluate(() => { localStorage.clear(); });
  }
});

test('only visible, playing Randomize sessions hold the screen awake', async ({ page }) => {
  await page.addInitScript(() => {
    let active = 0;
    const update = (by: number) => { document.documentElement.dataset.locks = String(active += by); };
    Object.defineProperty(navigator, 'wakeLock', { value: {
      request: async (type: string) => {
        if (type !== 'screen') throw Error(type);
        update(1);
        return { release: async () => { update(-1); } };
      },
    } });
  });
  await page.goto(app);
  const root = page.locator('html');
  await expect(button(page, 'Share')).toBeEnabled();
  await expect(root).not.toHaveAttribute('data-locks', '1');
  await page.keyboard.press('r');
  await expect(root).toHaveAttribute('data-locks', '1');
  await page.mouse.move(120, 190);
  await button(page, 'Pause or play').click();
  await expect(button(page, 'Play')).toBeVisible();
  await expect(root).toHaveAttribute('data-locks', '0');
  await button(page, 'Play').click();
  await expect(root).toHaveAttribute('data-locks', '1');
  for (const state of ['hidden', 'visible']) {
    await page.evaluate(state => {
      Object.defineProperty(document, 'visibilityState', { value: state, configurable: true });
      document.dispatchEvent(new Event('visibilitychange'));
    }, state);
    await expect(root).toHaveAttribute('data-locks', state === 'visible' ? '1' : '0');
  }
  await page.keyboard.press(']');
  await expect(root).toHaveAttribute('data-locks', '0');
});

test('a Randomize pick can be starred without adding every pick to Recents', async ({ page }) => {
  await page.goto(app + '?pattern=531');
  await button(page, 'More').click();
  await button(page, 'Randomize').click();
  await page.keyboard.press('Escape');
  await expect.poll(() => new URL(page.url()).searchParams.get('cat')).toBeTruthy();
  const stars = () => page.evaluate(() => JSON.parse(localStorage.getItem('jm_recent_patterns') ?? '[]'));
  expect(await stars()).toEqual([]);
  await page.keyboard.press('b');
  await expect.poll(stars).toContainEqual(expect.objectContaining({ favorite: true }));
  await page.keyboard.press('r');
  await expect.poll(stars).toHaveLength(1);
});

test('a narrow quick bar keeps overflow actions under More', async ({ page }) => {
  await page.setViewportSize({ width: 320, height: 620 });
  await page.goto(app);
  await expect(button(page, 'Next category')).toBeVisible();
  await expect(button(page, 'Share')).toHaveCount(0);
  await button(page, 'More').click();
  await expect(button(page, 'Share')).toBeVisible();
  await button(page, 'Edit quick bar').click();
  await expect(page.getByText('Under More at this width')).toBeVisible();
});
