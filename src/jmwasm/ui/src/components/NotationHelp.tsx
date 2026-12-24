import { Dialog } from '@base-ui/react/dialog';
import { IconHelpCircle, IconX } from '@tabler/icons-react';
import { useI18nContext } from '../i18n/i18n-react';
import { Button } from './ui/button';

export function NotationHelp() {
  const { LL } = useI18nContext();
  const t = LL.notation;
  const sections = [
    [t.basics(), [
      ['531', t.beats()],
      ['0 · 2', t.hold()],
      ['[33]', t.multiplex()],
      ['(4,4)', t.sync()],
      ['(4x,4x)', t.cross()],
    ]],
    [t.objects(), [
      ['3b · 3c · 3r', t.props()],
      ['5c*2', t.spins()],
      ['3r!', t.pancake()],
      ['4B · 4BB', t.bounce()],
    ]],
    [t.passing(), [
      ['J2:966', t.two()],
      ['J3:8', t.three()],
      ['3p 3', t.pass()],
      ['4.5p 3 3', t.fraction()],
      ['<3p 3 3|3p 3 3>', t.separate()],
    ]],
  ] as const;

  return (
    <Dialog.Root>
      <Dialog.Trigger render={<Button variant="ghost" size="icon-sm" type="button" aria-label={t.title()} title={t.title()} />}>
        <IconHelpCircle className="size-4 text-muted-foreground" />
      </Dialog.Trigger>
      <Dialog.Portal>
        <Dialog.Backdrop forceRender className="fixed inset-0 z-50 bg-black/40 supports-backdrop-filter:backdrop-blur-xs" />
        <Dialog.Popup
          className="fixed left-1/2 top-1/2 z-50 flex max-h-[calc(100dvh-1.5rem)] w-[calc(100vw-1.5rem)] max-w-[32rem] -translate-x-1/2 -translate-y-1/2 flex-col rounded-xl bg-popover text-sm text-popover-foreground shadow-xl ring-1 ring-foreground/10"
          onPointerDown={e => { e.stopPropagation(); }}
          onKeyDown={e => { if (e.key !== 'Escape') e.stopPropagation(); }}
        >
          <div className="flex items-center justify-between border-b py-2 pl-4 pr-2">
            <Dialog.Title className="text-base font-semibold">{t.title()}</Dialog.Title>
            <Dialog.Close render={<Button variant="ghost" size="icon-sm" aria-label={LL.sheet.close()} />}>
              <IconX />
            </Dialog.Close>
          </div>
          <div className="space-y-4 overflow-y-auto overscroll-contain p-4" tabIndex={0}>
            {sections.map(([title, rows]) => (
              <section key={title}>
                <h3 className="mb-1 font-semibold">{title}</h3>
                <dl>
                  {rows.map(([example, explanation]) => (
                    <div key={example} className="flex flex-wrap items-baseline gap-x-3 py-1">
                      <dt className="min-w-32"><code className="whitespace-pre rounded bg-muted px-1.5 py-0.5 text-[13px]">{example}</code></dt>
                      <dd className="flex-[1_1_10rem] text-muted-foreground">{explanation}</dd>
                    </div>
                  ))}
                </dl>
              </section>
            ))}
          </div>
        </Dialog.Popup>
      </Dialog.Portal>
    </Dialog.Root>
  );
}
