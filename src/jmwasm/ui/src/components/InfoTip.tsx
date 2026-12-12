import type { ReactNode } from 'react';
import { IconInfoCircle } from '@tabler/icons-react';
import { Popover, PopoverContent, PopoverTrigger } from './ui/popover';
import { useI18nContext } from '../i18n/i18n-react';

interface InfoTipProps {
  /** What the hint is about, for screen readers */
  name: string;
  children: ReactNode;
}

/** An ⓘ that shows a hint when the pointer rests on it, or when it is tapped or clicked */
export const InfoTip = ({ name, children }: InfoTipProps) => {
  const { LL } = useI18nContext();
  return (
    <Popover>
      <PopoverTrigger
        openOnHover
        delay={150}
        aria-label={LL.menu.hintFor({ name })}
        className="inline-flex shrink-0 items-center text-muted-foreground hover:text-foreground"
        onClick={(e) => { e.stopPropagation(); }}
      >
        <IconInfoCircle className="size-3.5" />
      </PopoverTrigger>
      <PopoverContent side="top" className="w-64 gap-1">
        {children}
      </PopoverContent>
    </Popover>
  );
};

/** A choice row's hints, one line for each choice that has one */
export const ChoiceHints = ({ choices }: { choices: { label: string; hint?: string }[] }) => (
  <>
    {choices.filter(c => c.hint).map(c => (
      <p key={c.label}><span className="font-medium">{c.label}:</span> {c.hint}</p>
    ))}
  </>
);
