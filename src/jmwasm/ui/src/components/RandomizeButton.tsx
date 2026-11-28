import { IconArrowsShuffle } from '@tabler/icons-react';
import { useI18nContext } from '../i18n/i18n-react';

interface RandomizeButtonProps {
  on: boolean;
  disabled: boolean;
  onChange: (on: boolean) => void;
}

/** Turns Randomize on and off; lit while it is on */
export const RandomizeButton = ({ on, disabled, onChange }: RandomizeButtonProps) => {
  const { LL } = useI18nContext();
  return (
    <div
      style={{
        backgroundColor: on ? 'rgba(147, 51, 234, 0.85)' : 'rgba(0, 0, 0, 0.45)',
        borderRadius: '4px',
        padding: '3px',
        pointerEvents: 'auto',
      }}
      onPointerDown={e => { e.stopPropagation(); }}
    >
      <button
        aria-label={LL.randomize.randomize()}
        aria-pressed={on}
        title={LL.randomize.randomize()}
        onClick={() => { onChange(!on); }}
        disabled={disabled}
        style={{
          background: 'transparent',
          border: 'none',
          color: 'white',
          opacity: disabled ? 0.35 : 1,
          padding: '4px',
          cursor: disabled ? 'default' : 'pointer',
          borderRadius: '3px',
          lineHeight: 0,
        }}
      >
        <IconArrowsShuffle size={18} />
      </button>
    </div>
  );
};
