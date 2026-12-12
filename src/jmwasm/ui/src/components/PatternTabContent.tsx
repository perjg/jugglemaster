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
  ComboboxGroup,
  ComboboxLabel,
  ComboboxCollection,
} from '@/components/ui/combobox';
import { Input } from '@/components/ui/input';
import { Button } from '@/components/ui/button';
import {
  categoryById, categoryGroups, categoryLabel, currentCategory, filterPatterns, findCurrent, openVersion, patternsIn, playOf,
  type Category, type CurrentPattern, type Pattern,
} from '@/lib/patterns';
import { titleIfTruncated } from '@/lib/utils';
import type { ObjectParam } from '@/hooks/useUrlParams';
import { applyLibraryPattern } from '@/lib/engine';
import { IconChevronLeft, IconChevronRight, IconChevronsLeft, IconChevronsRight } from '@tabler/icons-react';

const MAX_SEARCH_RESULTS = 50;

// The site a pattern opens with, shown after its name unless it is long or places its throws itself
const shownSite = (p: Pattern) => {
  const site = playOf(p, openVersion(p))?.site ?? '';
  return site.length > 24 || /[@>]\(/.test(site) || site === p.name ? '' : site;
};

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
  /** The objects a favourite was saved with ("" for the pattern's own) */
  object?: ObjectParam;
}

interface PatternTabContentProps {
  onPatternChange?: (name: string, data: string, style: string, fromLibrary: boolean, categoryId: string,
    ratios?: { hr: number; dr: number }) => void;
  onPushRecent?: (item: RecentPattern) => void;
  /** The pattern being juggled, which the comboboxes show */
  current: CurrentPattern;
  /** Moves to the previous (-1) or next (1) pattern in the current one's category */
  onStep: (step: number) => void;
  /** Plays the first pattern of the category step places on */
  onStepCategory: (step: number) => void;
}

export function PatternTabContent({ onPatternChange, onPushRecent, current, onStep, onStepCategory }: PatternTabContentProps) {
  const { LL } = useI18nContext();
  const { module, isLoaded } = useJMWasm();
  const { library, loading, error } = usePatternLibrary();

  // The juggled pattern resolved against the library; it selects the comboboxes
  const currentSelection = useMemo(() => {
    if (!library) return null;
    const pattern = findCurrent(library, current);
    if (!pattern) return null;
    const category = categoryById(library, currentCategory(pattern, current));
    if (!category) return null;
    return { category, pattern };
  }, [library, current]);

  // A category picked without a pattern yet, for the pattern juggled when it was picked
  const [userSelection, setUserSelection] = useState<{ category: Category | null; pattern: Pattern | null; for: CurrentPattern } | null>(null);
  const picking = userSelection !== null && userSelection.for === current;
  const selectedCategory = picking ? userSelection.category : currentSelection?.category ?? null;
  const selectedPattern = picking ? userSelection.pattern : currentSelection?.pattern ?? null;

  const [searchText, setSearchText] = useState('');
  const searching = searchText.trim() !== '';

  const groups = useMemo(() => (library ? categoryGroups(library) : []), [library]);

  // Free-text search runs across the whole library (not just the selected category); a site also finds
  // the same pattern written in another notation
  const searchResults = useMemo(() => {
    if (!library || !searching) return [];
    const keyOf = module && isLoaded
      ? (site: string) => module.ccall('jm_get_pattern_key', 'string', ['string'], [site]) as string
      : undefined;
    return filterPatterns(library.patterns, searchText, keyOf);
  }, [library, searching, searchText, module, isLoaded]);

  const patternsInCategory = useMemo(() => {
    if (!library || selectedCategory === null) return [];
    return patternsIn(library, selectedCategory.id);
  }, [library, selectedCategory]);

  const applyPattern = useCallback((pattern: Pattern, categoryId: string) => {
    if (!module || !isLoaded) return;
    const play = applyLibraryPattern(module, pattern);
    onPatternChange?.(pattern.name, play.site, play.style, true, categoryId, { hr: play.hr, dr: play.dr });
    const category = library ? categoryById(library, categoryId) : null;
    onPushRecent?.({
      name: pattern.name, data: play.site, style: play.style, categoryId,
      categoryName: category ? categoryLabel(category) : '', hr: play.hr, dr: play.dr,
      ...(play.version === 'js' ? { engine: 'js' as const } : {}),
    });
  }, [module, isLoaded, library, onPatternChange, onPushRecent]);

  // No initial engine-apply here: Canvas applies the URL pattern at startup;
  // initialSelection only preselects the comboboxes.

  // A picked category starts juggling its first pattern
  const handleCategoryChange = (value: Category | null) => {
    const first = library && value ? patternsIn(library, value.id)[0] : undefined;
    if (value && first) {
      setUserSelection(null);
      applyPattern(first, value.id);
      return;
    }
    setUserSelection({ category: value, pattern: null, for: current });
  };

  const handlePatternChange = (value: Pattern | null) => {
    const category = selectedCategory;
    setUserSelection(null);
    if (value !== null) {
      applyPattern(value, category && value.categories.includes(category.id) ? category.id : value.categories[0]);
    }
  };

  const handleSearchResult = (pattern: Pattern) => {
    // The comboboxes follow the juggled pattern, so clearing the search shows the pick
    setUserSelection(null);
    applyPattern(pattern, pattern.categories[0]);
  };

  const homeLabel = (pattern: Pattern) => {
    const category = library ? categoryById(library, pattern.categories[0]) : null;
    return category ? categoryLabel(category) : '';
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
          id="pattern-search"
          type="search"
          value={searchText}
          onChange={(e) => { setSearchText(e.target.value); }}
          placeholder={LL.menu.searchPlaceholder()}
          aria-label={LL.menu.searchPlaceholder()}
          className="text-[16px] sm:text-xs"
          disabled={!isLoaded}
        />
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
                {shownSite(p) && <span className="text-muted-foreground"> ({shownSite(p)})</span>}
                <span className="block truncate text-xs text-muted-foreground" onMouseEnter={titleIfTruncated}>{homeLabel(p)}</span>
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
        <div className="flex items-center gap-1">
        <Button
          size="icon"
          variant="outline"
          className="size-9 shrink-0"
          aria-label={LL.commands.previousCategory()}
          title={LL.commands.previousCategory()}
          disabled={!isLoaded || groups.length === 0}
          onClick={() => { onStepCategory(-1); }}
        >
          <IconChevronsLeft className="size-4" />
        </Button>
        <div className="min-w-0 flex-1">
        <Combobox
          items={groups}
          value={selectedCategory}
          onValueChange={(value: Category | null) => {
            handleCategoryChange(value);
          }}
          onOpenChange={handleComboboxOpenChange}
          itemToStringLabel={(cat: Category) => categoryLabel(cat)}
          isItemEqualToValue={(a: Category, b: Category) => a.id === b.id}
          modal={false}
        >
          <ComboboxInput
            placeholder={LL.menu.patternsSelectCategory()}
            onMouseEnter={titleIfTruncated}
            disabled={!isLoaded || groups.length === 0}
          />
          <ComboboxContent>
            <ComboboxEmpty>
              {LL.menu.patternsNoCategory()}
            </ComboboxEmpty>
            <ComboboxList>
              {(group: { value: string; items: Category[] }) => (
                <ComboboxGroup key={group.value} items={group.items}>
                  <ComboboxLabel>{group.value}</ComboboxLabel>
                  <ComboboxCollection>
                    {(item: Category) => (
                      <ComboboxItem key={item.id} value={item}>
                        {item.name}
                      </ComboboxItem>
                    )}
                  </ComboboxCollection>
                </ComboboxGroup>
              )}
            </ComboboxList>
          </ComboboxContent>
        </Combobox>
        </div>
        <Button
          size="icon"
          variant="outline"
          className="size-9 shrink-0"
          aria-label={LL.commands.nextCategory()}
          title={LL.commands.nextCategory()}
          disabled={!isLoaded || groups.length === 0}
          onClick={() => { onStepCategory(1); }}
        >
          <IconChevronsRight className="size-4" />
        </Button>
        </div>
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
                  {shownSite(item) ? ` (${shownSite(item)})` : ''}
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

      {selectedCategory === null && groups.length > 0 && (
        <p className="text-sm text-muted-foreground">
          {LL.menu.patternsNoCategory()}
        </p>
      )}
      </>
      )}
    </div>
  );
}
