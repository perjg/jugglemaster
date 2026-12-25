import { test, expect, type Page } from '@playwright/test';

interface EngineModule {
  ccall: (name: string, returnType: string, argTypes: string[], args: unknown[]) => unknown;
}

const APP_URL = 'http://localhost:5180/';

/** The pattern the engine is juggling */
const playing = (page: Page) => page.evaluate(() => {
  const m = (window as unknown as { Module: EngineModule }).Module;
  return {
    name: m.ccall('jm_get_pattern_name', 'string', [], []) as string,
    site: m.ccall('jm_get_site', 'string', [], []) as string,
  };
});

/** The pattern the link names */
const linked = (page: Page) => {
  const params = new URL(page.url()).searchParams;
  return params.get('name') ?? params.get('pattern');
};

test.describe('Web app', () => {
  test.beforeEach(async ({ page }) => {
    await page.goto(APP_URL + '?pattern=3');
    await page.waitForFunction(() => {
      const w = window as unknown as { Module?: EngineModule; __JMWASM_LOADED__?: boolean };
      return w.__JMWASM_LOADED__ === true && w.Module?.ccall('jm_get_site', 'string', [], []) === '3';
    });
  });

  test('next category plays the pattern the link names', async ({ page }) => {
    await page.getByRole('button', { name: 'Next category' }).first().click();
    await expect.poll(() => linked(page)).not.toBeNull();
    await expect.poll(async () => (await playing(page)).name).toBe(linked(page));
  });

  test('an entered siteswap plays', async ({ page }) => {
    await page.getByRole('button', { name: 'Menu' }).click();
    const input = page.getByPlaceholder('e.g., 3, 441, 534');
    await input.fill('531');
    await input.press('Enter');
    await expect.poll(async () => (await playing(page)).site).toBe('531');
  });

  test('a library pattern plays', async ({ page }) => {
    await page.getByRole('button', { name: 'Menu' }).click();
    await page.getByRole('tab', { name: 'Pattern' }).click();
    await page.getByLabel('Search patterns…').fill('Mills Mess');
    const result = page.getByRole('button', { name: /Mills Mess/ }).first();
    const name = await result.locator('span').first().textContent();
    await result.click();
    await expect.poll(async () => (await playing(page)).name).toBe(name);
  });
});
