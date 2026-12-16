import { useState } from 'react';
import { Dialog } from '@base-ui/react/dialog';
import { IconInfoCircle, IconX } from '@tabler/icons-react';
import { Button } from './ui/button';
import { useI18nContext } from '../i18n/i18n-react';
import type { TranslationFunctions } from '../i18n/i18n-types';

// Kept in step with index.html, which has the same text for search engines, and the Apple apps' About.swift
export const PROJECT_URL = 'https://github.com/perjg/jugglemaster';
export const WEB_URL = 'https://jugglemaster.net';

const paragraphs = (LL: TranslationFunctions) => [
  LL.history.p1(), LL.history.p2(), LL.history.p3(), LL.history.p4(), LL.history.p5(), LL.history.p6(),
  LL.history.p7(), LL.history.p8(), LL.history.p9(), LL.history.p10(), LL.history.p11(), LL.history.p12(),
];

const enhancements = (LL: TranslationFunctions) => [
  LL.history.e1(), LL.history.e2(), LL.history.e3(), LL.history.e4(), LL.history.e5(), LL.history.e6(),
  LL.history.e7(), LL.history.e8(),
];

/** The engines' history and what is new, opened from the About tab */
export function HowItWorksDialog({ className }: { className?: string }) {
  const { LL } = useI18nContext();
  const [open, setOpen] = useState(false);

  return (
    <Dialog.Root open={open} onOpenChange={setOpen}>
      <Dialog.Trigger render={<Button variant="outline" size="sm" className={className} />}>
        <IconInfoCircle /> {LL.history.title()}
      </Dialog.Trigger>
      <Dialog.Portal>
        <Dialog.Backdrop className="fixed inset-0 z-50 bg-black/40 supports-backdrop-filter:backdrop-blur-xs" />
        <Dialog.Popup
          data-testid="how-it-works"
          className="bg-popover text-popover-foreground ring-foreground/10 fixed top-1/2 left-1/2 z-50 flex max-h-[calc(100dvh-2rem)] w-[calc(100vw-2rem)] max-w-2xl -translate-x-1/2 -translate-y-1/2 flex-col gap-3 overflow-y-auto rounded-lg p-4 text-sm shadow-lg ring-1"
          onPointerDown={e => { e.stopPropagation(); }}
        >
          <Dialog.Title className="pr-8 text-base font-medium">{LL.history.title()}</Dialog.Title>
          <Dialog.Close
            render={<Button variant="ghost" size="icon-sm" className="absolute top-3 right-3" aria-label={LL.sheet.close()} />}
          >
            <IconX />
          </Dialog.Close>
          <p>
            {LL.history.projectPage()}:{' '}
            <a href={PROJECT_URL} target="_blank" rel="noreferrer" className="underline underline-offset-2">
              {PROJECT_URL.replace('https://', '')}
            </a>
          </p>
          <p>
            {LL.history.webVersion()}:{' '}
            <a href={WEB_URL} target="_blank" rel="noreferrer" className="underline underline-offset-2">{WEB_URL}</a>
          </p>
          {paragraphs(LL).map(p => <p key={p}>{p}</p>)}
          <h3 className="font-medium">{LL.history.enhancements()}</h3>
          <ul className="list-disc space-y-1 pl-5">
            {enhancements(LL).map(e => <li key={e}>{e}</li>)}
          </ul>
        </Dialog.Popup>
      </Dialog.Portal>
    </Dialog.Root>
  );
}
