// The engine's extraZoom range (MIN/MAX_EXTRA_ZOOM): small steps in from the framed view, four large ones out
const ZOOM_STEP = 0.05;
const ZOOM_OUT_STEP = 0.2;
export const ZOOM_MIN = -0.8;
export const ZOOM_MAX = 0.9;
export const ZOOM_EPS = 0.005;

// The step from level towards the framed view (0) never passes it, so out then in comes back to it
const zoomInStep = (level: number) => (level < -ZOOM_EPS ? Math.min(ZOOM_OUT_STEP, -level) : ZOOM_STEP);
const zoomOutStep = (level: number) => (level > ZOOM_EPS ? Math.min(ZOOM_STEP, level) : ZOOM_OUT_STEP);

export const zoomIn = (module: typeof Module) => { module._jm_zoom(zoomInStep(module._jm_get_zoom())); };
export const zoomOut = (module: typeof Module) => { module._jm_zoom(-zoomOutStep(module._jm_get_zoom())); };
