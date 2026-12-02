import { useState, useMemo, useCallback } from 'react';
import { useI18nContext } from '@/i18n/i18n-react';
import { usePatternLibrary } from '@/hooks/usePatternLibrary';
import { useJMWasm } from '@/hooks/useJMWasm';
import {
  Combobox,
  ComboboxInput,
  ComboboxContent,
  ComboboxEmpty,
  ComboboxItem,
  ComboboxList,
} from '@/components/ui/combobox';
import { Input } from '@/components/ui/input';
import { Button } from '@/components/ui/button';
import { filterPatterns } from '@/lib/patterns';
import { titleIfTruncated } from '@/lib/utils';
import { applyLibraryPattern, isJuggleSaverPattern } from '@/lib/engine';
import { findCurrent, type CurrentPattern } from '@/lib/patterns';
import { IconChevronLeft, IconChevronRight } from '@tabler/icons-react';
import type { Category, Pattern, SourceFilter } from '@/lib/patterns';

const MAX_SEARCH_RESULTS = 50;

export interface RecentPattern {
  name: string;
  data: string;
  style: string;
  categoryId: string;
  categoryName: string;
  /** "js" for a JuggleSaver library pattern; older entries say so with style "JuggleSaver" */
  engine?: 'js';
  /** The library pattern's height and dwell ratios */
  hr?: number;
  dr?: number;
  favorite?: boolean;
}

interface PatternTabContentProps {
  onPatternChange?: (name: string, data: string, style: string, fromLibrary: boolean, categoryId: string) => void;
  onPushRecent?: (item: RecentPattern) => void;
  /** The pattern being juggled, which the comboboxes show */
  current: CurrentPattern;
  /** Moves to the previous (-1) or next (1) pattern in the current one's category */
  onStep: (step: number) => void;
}

export function PatternTabContent({ onPatternChange, onPushRecent, current, onStep }: PatternTabContentProps) {
  const { LL } = useI18nContext();
  const { module, isLoaded } = useJMWasm();
  const { library, loading, error } = usePatternLibrary();

  // The juggled pattern resolved against the library; it selects the comboboxes
  const currentSelection = useMemo(() => {
    if (!library) return null;
    const pattern = findCurrent(library, current);
    if (!pattern) return null;
    const category = library.categories.find(c => c.id === pattern.categoryId);
    if (!category) return null;
    return { category, pattern };
  }, [library, current]);

  // A category picked without a pattern yet, for the pattern juggled when it was picked
  const [userSelection, setUserSelection] = useState<{ category: Category | null; pattern: Pattern | null; for: CurrentPattern } | null>(null);
  const picking = userSelection !== null && userSelection.for === current;
  const selectedCategory = picking ? userSelection.category : currentSelection?.category ?? null;
  const selectedPattern = picking ? userSelection.pattern : currentSelection?.pattern ?? null;

  const [searchText, setSearchText] = useState('');
  const [sourceFilter, setSourceFilter] = useState<SourceFilter>('all');
  const searching = searchText.trim() !== '';

  const categories = useMemo(() => {
    if (!library) return [];
    return library.categories.filter(c => sourceFilter === 'all' || c.source === sourceFilter);
  }, [library, sourceFilter]);

  // Free-text search runs across the whole library (not just the selected category)
  const searchResults = useMemo(() => {
    if (!library || !searching) return [];
    return filterPatterns(library.patterns, searchText, sourceFilter);
  }, [library, searching, searchText, sourceFilter]);

  const patternsInCategory = useMemo(() => {
    if (!library || selectedCategory === null) return [];
    return library.patterns.filter((p) => p.categoryId === selectedCategory.id);
  }, [library, selectedCategory]);

  const applyPattern = useCallback((pattern: Pattern, addToRecent = true) => {
    if (!module || !isLoaded) return;
    const isJuggleSaver = isJuggleSaverPattern(pattern);
    const styleName = applyLibraryPattern(module, pattern);
    onPatternChange?.(pattern.name, pattern.data, styleName, true, pattern.categoryId);
    if (addToRecent) {
      onPushRecent?.({
        name: pattern.name, data: pattern.data, style: styleName, categoryId: pattern.categoryId,
        categoryName: pattern.categoryName, hr: pattern.hr, dr: pattern.dr,
        ...(isJuggleSaver ? { engine: 'js' as const } : {}),
      });
    }
  }, [module, isLoaded, onPatternChange, onPushRecent]);

  // No initial engine-apply here: Canvas applies the URL pattern at startup;
  // initialSelection only preselects the comboboxes.

  const handleCategoryChange = (value: Category | null) => {
    setUserSelection({ category: value, pattern: null, for: current });
  };

  const handlePatternChange = (value: Pattern | null) => {
    setUserSelection(null);
    if (value !== null) {
      applyPattern(value);
    }
  };

  const handleSearchResult = (pattern: Pattern) => {
    // The comboboxes follow the juggled pattern, so clearing the search shows the pick
    setUserSelection(null);
    applyPattern(pattern);
  };

  /** Workaround for aria-hidden bug: when combobox closes, focus is inside the Sheet;
   * Base UI may try to set aria-hidden on the Sheet. Blur first so no descendant has focus,
   * then refocus on next frame after cleanup runs. */
  const handleComboboxOpenChange = (open: boolean) => {
    if (open) return;
    const active = document.activeElement as HTMLElement | null;
    if (active?.blur) {
      active.blur();
      requestAnimationFrame(() => {
        active.focus();
      });
    }
  };

  if (loading) {
    return (
      <p className="text-sm text-muted-foreground">
        {LL.menu.patternsLoading()}
      </p>
    );
  }

  if (error) {
    return (
      <p className="text-sm text-destructive">
        {LL.menu.patternsLoadError()}
      </p>
    );
  }

  return (
    <div className="space-y-4">
      <div className="flex items-center gap-2">
        <Input
          type="search"
          value={searchText}
          onChange={(e) => { setSearchText(e.target.value); }}
          placeholder={LL.menu.searchPlaceholder()}
          aria-label={LL.menu.searchPlaceholder()}
          className="text-[16px] sm:text-xs"
          disabled={!isLoaded}
        />
        <div className="flex gap-1">
          {([
            { value: 'all', label: LL.menu.filterAll() },
            { value: 'jm', label: LL.menu.filterJm() },
            { value: 'js', label: LL.menu.filterJs() },
          ] as const).map(({ value, label }) => (
            <Button
              key={value}
              size="sm"
              variant={sourceFilter === value ? 'default' : 'outline'}
              className="px-2 text-xs"
              onClick={() => { setSourceFilter(value); }}
            >
              {label}
            </Button>
          ))}
        </div>
      </div>

      {searching && (
        <div className="space-y-1">
          {searchResults.length === 0 && (
            <p className="text-sm text-muted-foreground">{LL.menu.searchNoResults()}</p>
          )}
          <div className="max-h-72 space-y-0.5 overflow-y-auto">
            {searchResults.slice(0, MAX_SEARCH_RESULTS).map((p) => (
              <button
                key={p.id}
                onClick={() => { handleSearchResult(p); }}
                className="block w-full rounded-sm px-2 py-1.5 text-left text-sm hover:bg-muted"
              >
                <span className="font-medium">{p.name}</span>
                {p.data !== '' && <span className="text-muted-foreground"> ({p.data})</span>}
                <span className="block truncate text-xs text-muted-foreground" onMouseEnter={titleIfTruncated}>{p.categoryName}</span>
              </button>
            ))}
          </div>
          {searchResults.length > MAX_SEARCH_RESULTS && (
            <p className="text-xs text-muted-foreground">
              {LL.menu.searchTruncated({ shown: MAX_SEARCH_RESULTS, total: searchResults.length })}
            </p>
          )}
        </div>
      )}

      {!searching && (
      <>
      <div className="space-y-1.5">
        <label className="text-sm font-medium">
          {LL.menu.category()}
        </label>
        <Combobox
          items={categories}
          value={selectedCategory}
          onValueChange={(value) => {
            handleCategoryChange(value);
          }}
          onOpenChange={handleComboboxOpenChange}
          itemToStringLabel={(cat) => cat.name}
          isItemEqualToValue={(a, b) => a.id === b.id}
          modal={false}
        >
          <ComboboxInput
            placeholder={LL.menu.patternsSelectCategory()}
            onMouseEnter={titleIfTruncated}
            disabled={!isLoaded || categories.length === 0}
          />
          <ComboboxContent>
            <ComboboxEmpty>
              {LL.menu.patternsNoCategory()}
            </ComboboxEmpty>
            <ComboboxList>
              {(item: Category) => (
                <ComboboxItem key={item.id} value={item}>
                  {item.name}
                </ComboboxItem>
              )}
            </ComboboxList>
          </ComboboxContent>
        </Combobox>
      </div>

      <div className="space-y-1.5">
        <label className="text-sm font-medium">
          {LL.menu.pattern()}
        </label>
        <div className="flex items-center gap-1">
        <Button
          size="icon"
          variant="outline"
          className="size-9 shrink-0"
          aria-label={LL.menu.patternPrevious()}
          title={LL.menu.patternPrevious()}
          disabled={!isLoaded || currentSelection === null}
          onClick={() => { onStep(-1); }}
        >
          <IconChevronLeft className="size-4" />
        </Button>
        <div className="min-w-0 flex-1">
        <Combobox
          items={patternsInCategory}
          value={selectedPattern}
          onValueChange={(value) => {
            handlePatternChange(value);
          }}
          onOpenChange={handleComboboxOpenChange}
          itemToStringLabel={(p) => p.name}
          isItemEqualToValue={(a, b) => a.id === b.id}
          modal={false}
        >
          <ComboboxInput
            placeholder={LL.menu.patternsSelectPattern()}
            onMouseEnter={titleIfTruncated}
            disabled={!isLoaded || selectedCategory === null || patternsInCategory.length === 0}
          />
          <ComboboxContent>
            <ComboboxEmpty>
              {LL.menu.patternsNoPatterns()}
            </ComboboxEmpty>
            <ComboboxList>
              {(item: Pattern) => (
                <ComboboxItem key={item.id} value={item}>
                  {item.name}
                  {item.data ? ` (${item.data})` : ''}
                </ComboboxItem>
              )}
            </ComboboxList>
          </ComboboxContent>
        </Combobox>
        </div>
        <Button
          size="icon"
          variant="outline"
          className="size-9 shrink-0"
          aria-label={LL.menu.patternNext()}
          title={LL.menu.patternNext()}
          disabled={!isLoaded || currentSelection === null}
          onClick={() => { onStep(1); }}
        >
          <IconChevronRight className="size-4" />
        </Button>
        </div>
      </div>

      {selectedCategory === null && categories.length > 0 && (
        <p className="text-sm text-muted-foreground">
          {LL.menu.patternsNoCategory()}
        </p>
      )}
      </>
      )}
    </div>
  );
}
