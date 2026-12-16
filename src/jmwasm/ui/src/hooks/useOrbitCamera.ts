import { useRef, useEffect } from 'react';

export const useOrbitCamera = (
  module: typeof Module | null,
  isLoaded: boolean,
  /** The camera was turned by hand, which stops it moving on its own */
  onCameraTurned: () => void,
  /** A double-click: the camera turning round or still */
  onToggleRotate: () => void
) => {
  const containerRef = useRef<HTMLDivElement | null>(null);
  const hasTurned = useRef(false);
  const onCameraTurnedRef = useRef(onCameraTurned);
  const onToggleRotateRef = useRef(onToggleRotate);
  useEffect(() => {
    onCameraTurnedRef.current = onCameraTurned;
    onToggleRotateRef.current = onToggleRotate;
  }, [onCameraTurned, onToggleRotate]);

  useEffect(() => {
    const el = containerRef.current;
    if (!el || !module || !isLoaded) return;

    // Dragging orbits; the right or middle button, Shift or two fingers pan
    const pointers = new Map<number, { x: number; y: number }>();
    let panning = false;

    const centre = () => {
      let x = 0, y = 0;
      for (const p of pointers.values()) { x += p.x; y += p.y; }
      return { x: x / pointers.size, y: y / pointers.size };
    };

    const onPointerDown = (e: PointerEvent) => {
      if ((e.target as Element).closest('button')) return;
      el.setPointerCapture(e.pointerId);
      pointers.set(e.pointerId, { x: e.clientX, y: e.clientY });
      panning = pointers.size > 1 || e.button === 1 || e.button === 2 || e.shiftKey;
    };

    const onPointerMove = (e: PointerEvent) => {
      if (!pointers.has(e.pointerId)) return;
      e.preventDefault();
      const before = centre();
      pointers.set(e.pointerId, { x: e.clientX, y: e.clientY });
      const after = centre();
      const rect = el.getBoundingClientRect();
      if (panning) {
        module._jm_pan_camera((after.x - before.x) / rect.height, (after.y - before.y) / rect.height);
        return;
      }
      module._jm_orbit_camera((after.x - before.x) / rect.width, (after.y - before.y) / rect.height);
      if (!hasTurned.current) {
        onCameraTurnedRef.current();
        hasTurned.current = true;
      }
    };

    const onPointerUp = (e: PointerEvent) => {
      if (el.hasPointerCapture(e.pointerId)) el.releasePointerCapture(e.pointerId);
      pointers.delete(e.pointerId);
      if (pointers.size === 0) {
        panning = false;
        hasTurned.current = false;
      }
    };

    const onContextMenu = (e: MouseEvent) => {
      if (!(e.target as Element).closest('button')) e.preventDefault();
    };

    const onDblClick = (e: MouseEvent) => {
      if ((e.target as Element).closest('button')) return;
      onToggleRotateRef.current();
    };

    el.addEventListener('pointerdown', onPointerDown);
    el.addEventListener('pointermove', onPointerMove, { passive: false });
    el.addEventListener('pointerup', onPointerUp);
    el.addEventListener('pointercancel', onPointerUp);
    el.addEventListener('dblclick', onDblClick);
    el.addEventListener('contextmenu', onContextMenu);

    return () => {
      el.removeEventListener('pointerdown', onPointerDown);
      el.removeEventListener('pointermove', onPointerMove);
      el.removeEventListener('pointerup', onPointerUp);
      el.removeEventListener('pointercancel', onPointerUp);
      el.removeEventListener('dblclick', onDblClick);
      el.removeEventListener('contextmenu', onContextMenu);
    };
  }, [module, isLoaded]);

  return containerRef;
};
