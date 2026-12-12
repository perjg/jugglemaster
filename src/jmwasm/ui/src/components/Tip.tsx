import type { ReactNode } from 'react';
import { cn } from '@/lib/utils';

/** A label over a control while the pointer rests on it (not while its popover is open) */
export const Tip = ({ text, children, className }: { text: string; children: ReactNode; className?: string }) => (
  <span className={cn('group relative flex', className)}>
    {children}
    <span
      role="tooltip"
      className="pointer-events-none absolute bottom-full left-1/2 z-10 mb-1.5 -translate-x-1/2 whitespace-nowrap rounded bg-black/85 px-1.5 py-0.5 text-[11px] text-white opacity-0 transition-opacity group-hover:opacity-100 group-hover:delay-300 group-has-[[data-popup-open]]:hidden"
    >
      {text}
    </span>
  </span>
);
