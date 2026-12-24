import { useState } from 'react';

function favoritesAndRecents<T extends { favorite?: boolean }>(items: T[], maxRecents: number): T[] {
  return [...items.filter(i => i.favorite), ...items.filter(i => !i.favorite).slice(0, maxRecents)];
}

export function useRecentItems<T extends { favorite?: boolean }>(
  storageKey: string,
  isEqual: (a: T, b: T) => boolean,
  maxRecents = 10,
) {
  const [items, setItems] = useState<T[]>(() => {
    try {
      const raw = localStorage.getItem(storageKey);
      return raw ? (JSON.parse(raw) as T[]) : [];
    } catch {
      return [];
    }
  });

  const persist = (next: T[]) => {
    try { localStorage.setItem(storageKey, JSON.stringify(next)); } catch { /* storage unavailable */ }
  };

  /** Moves `item` to the front; an entry it replaces keeps what `item` does not say (a favourite stays one) */
  const push = (item: T) => {
    setItems(prev => {
      const existing = prev.find(p => isEqual(p, item));
      const deduped = prev.filter(p => !isEqual(p, item));
      const next = favoritesAndRecents([existing ? { ...existing, ...item } : item, ...deduped], maxRecents);
      persist(next);
      return next;
    });
  };

  const remove = (item: T) => {
    setItems(prev => {
      const next = prev.filter(p => !isEqual(p, item));
      persist(next);
      return next;
    });
  };

  /** `star` is stored with the item when it becomes a favourite, `unstar` when it stops being one */
  const toggleFavorite = (item: T, star: Partial<T> = {}, unstar: Partial<T> = {}) => {
    setItems(prev => {
      const next = favoritesAndRecents(
        prev.map(p => isEqual(p, item) ? { ...p, ...(p.favorite ? unstar : star), favorite: !p.favorite } : p),
        maxRecents,
      );
      persist(next);
      return next;
    });
  };

  return { items, push, remove, toggleFavorite };
}
