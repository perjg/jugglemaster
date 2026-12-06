import { useState } from 'react';
import { Button } from '@/components/ui/button';
import { Slider } from '@/components/ui/slider';
import { useJMWasm } from '@/hooks/useJMWasm';
import { useI18nContext } from '@/i18n/i18n-react';

// jm_set_night_tuning's values, in its order, with the engine's defaults (gNightTuning in render_shader.cpp)
const TUNING = [
  { min: 0, max: 1, step: 0.01, def: 0.25 },
  { min: 0, max: 1, step: 0.01, def: 0.3 },
  { min: 0, max: 0.8, step: 0.01, def: 0.22 },
  { min: 0, max: 3, step: 0.05, def: 1.0 },
  { min: 0, max: 1, step: 0.01, def: 0.35 },
] as const;

/** Sliders for how the night stage's light-up props look: trail length, opacity and width, halo size and opacity */
export function NightTuning() {
  const { LL } = useI18nContext();
  const { module } = useJMWasm();
  const [values, setValues] = useState(() => TUNING.map((t, i) => module?._jm_get_night_tuning(i) ?? t.def));
  const labels = [LL.menu.trailLength(), LL.menu.trailOpacity(), LL.menu.trailWidth(), LL.menu.haloSize(), LL.menu.haloOpacity()];

  const set = (i: number, v: number) => {
    module?._jm_set_night_tuning(i, v);
    setValues(prev => prev.map((p, j) => (j === i ? v : p)));
  };

  return (
    <div className="space-y-2 rounded-md border p-2">
      {TUNING.map((t, i) => (
        <div key={i} className="space-y-1">
          <div className="flex items-center justify-between">
            <label htmlFor={`night-tuning-${String(i)}`} className="text-xs font-medium">{labels[i]}</label>
            <p className="text-xs text-muted-foreground tabular-nums">{values[i].toFixed(2)}</p>
          </div>
          <Slider
            id={`night-tuning-${String(i)}`}
            min={t.min}
            max={t.max}
            step={t.step}
            value={[values[i]]}
            onValueChange={(value: number | readonly number[]) => { set(i, typeof value === 'number' ? value : value[0]); }}
            aria-label={labels[i]}
          />
        </div>
      ))}
      <Button variant="outline" size="sm" onClick={() => { TUNING.forEach((t, i) => { set(i, t.def); }); }}>
        {LL.menu.reset()}
      </Button>
    </div>
  );
}
