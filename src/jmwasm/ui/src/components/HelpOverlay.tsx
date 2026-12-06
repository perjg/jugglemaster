import { Dialog } from '@base-ui/react/dialog';
import { IconX } from '@tabler/icons-react';
import { Button } from './ui/button';
import { useI18nContext } from '../i18n/i18n-react';
import { COMMANDS, COMMAND_GROUPS, keyLabel } from '@/lib/commands';

interface HelpOverlayProps {
  open: boolean;
  onOpenChange: (open: boolean) => void;
}

/** Every command and its key, from the command table, in its groups */
export const HelpOverlay = ({ open, onOpenChange }: HelpOverlayProps) => {
  const { LL } = useI18nContext();
  return (
    <Dialog.Root open={open} onOpenChange={onOpenChange}>
      <Dialog.Portal>
        <Dialog.Backdrop className="fixed inset-0 z-50 bg-black/40 supports-backdrop-filter:backdrop-blur-xs" />
        <Dialog.Popup
          data-testid="help"
          className="bg-popover text-popover-foreground ring-foreground/10 fixed top-1/2 left-1/2 z-50 flex max-h-[calc(100dvh-2rem)] w-[calc(100vw-2rem)] max-w-2xl -translate-x-1/2 -translate-y-1/2 flex-col gap-3 overflow-y-auto rounded-lg p-4 text-sm shadow-lg ring-1"
          onPointerDown={e => { e.stopPropagation(); }}
        >
          <Dialog.Title className="pr-8 text-base font-medium">{LL.commands.help()}</Dialog.Title>
          <Dialog.Close
            render={<Button variant="ghost" size="icon-sm" className="absolute top-3 right-3" aria-label={LL.sheet.close()} />}
          >
            <IconX />
          </Dialog.Close>
          <div className="grid gap-x-6 gap-y-4 sm:grid-cols-2">
            {COMMAND_GROUPS.map(group => (
              <div key={group} className="space-y-1">
                <h3 className="text-xs font-medium text-muted-foreground">{LL.commandGroups[group]()}</h3>
                {COMMANDS.filter(c => c.group === group).map(c => (
                  <div key={c.id} className="flex items-center justify-between gap-3">
                    <span>{LL.commands[c.id]()}</span>
                    <kbd className="min-w-6 rounded border border-input bg-muted px-1.5 text-center font-mono text-xs">
                      {keyLabel(c.id, LL.quickbar.space())}
                    </kbd>
                  </div>
                ))}
              </div>
            ))}
          </div>
        </Dialog.Popup>
      </Dialog.Portal>
    </Dialog.Root>
  );
};
