import type { ReactNode } from 'react';
import { IconBallSegmented, IconClub, IconFish, IconObjectsDefault, IconRing } from '@/components/ObjectIcons';
import { ClubDecoration, ObjectType } from '@/constants/jmlib';
import type { TranslationFunctions } from '@/i18n/i18n-types';
import type { ObjectName } from '@/lib/patterns/types';

/** The kinds of object the picker offers */
export const OBJECT_KINDS: readonly number[] = [ObjectType.BALL, ObjectType.CLUB, ObjectType.RING];

/** A kind's style that is picked again for each pattern (JM_STYLE_RANDOM) */
export const STYLE_RANDOM = 0;

/** Each kind's styles the picker offers (jm_set_object_style), Random last */
export const KIND_STYLES: Record<number, readonly number[]> = {
  [ObjectType.BALL]: [1, 2, 3, 4, STYLE_RANDOM],
  [ObjectType.CLUB]: [1, 2, 3, STYLE_RANDOM],
  [ObjectType.RING]: [1, 2, STYLE_RANDOM],
};

/** The kinds the picker offers, with DEFAULT (the site's own objects) first when the site has them */
export function kindsOffered(ownObjects: boolean): number[] {
  return [...(ownObjects ? [ObjectType.DEFAULT] : []), ...OBJECT_KINDS];
}

/** The kind of an object type (BALL, CLUB or RING), or DEFAULT for the site's own objects */
export function objectKind(type: number): number {
  return type === ObjectType.FISH ? ObjectType.CLUB : OBJECT_KINDS.includes(type) ? type : ObjectType.DEFAULT;
}

/** The kinds in jm_get_object_kinds' bits */
export function kindsOfBits(bits: number): number[] {
  return OBJECT_KINDS.filter(k => (bits & (1 << k)) !== 0);
}

/** The library's name for the objects of a type, whose site made for them (js.sites) it plays */
export function objectSiteName(type: number): ObjectName | null {
  if (type === ObjectType.FISH) return 'fish';
  const kind = objectKind(type);
  return kind === ObjectType.BALL ? 'ball' : kind === ObjectType.CLUB ? 'club' : kind === ObjectType.RING ? 'ring' : null;
}

export const KIND_ICONS: Record<number, (p: { className?: string }) => ReactNode> = {
  [ObjectType.DEFAULT]: IconObjectsDefault,
  [ObjectType.BALL]: IconBallSegmented,
  [ObjectType.CLUB]: IconClub,
  [ObjectType.RING]: IconRing,
};

/** The icon of an object type's kind; the fish club, a club style, has its own */
export function objectIcon(type: number, className: string): ReactNode {
  const Icon = type === ObjectType.FISH ? IconFish : KIND_ICONS[objectKind(type)];
  return <Icon className={className} />;
}

/** The name of an object type's kind */
export function kindName(LL: TranslationFunctions, type: number): string {
  const kind = objectKind(type);
  return kind === ObjectType.BALL ? LL.menu.objectBalls() : kind === ObjectType.CLUB ? LL.menu.objectClubs()
    : kind === ObjectType.RING ? LL.menu.objectRings() : LL.menu.objectDefault();
}

/** The heading over a kind's styles */
export function styleHeading(LL: TranslationFunctions, kind: number): string {
  return kind === ObjectType.BALL ? LL.menu.objectLookBalls() : kind === ObjectType.CLUB ? LL.menu.objectLookClubs()
    : LL.menu.objectLookRings();
}

/** The name of one of a kind's styles */
export function styleName(LL: TranslationFunctions, kind: number, style: number): string {
  if (style === STYLE_RANDOM) return LL.menu.lookRandom();
  if (kind === ObjectType.BALL) {
    return [LL.menu.lookSolid(), LL.menu.lookBeanbag(), LL.menu.lookStage(), LL.menu.lookSilicone()][style - 1];
  }
  if (kind === ObjectType.CLUB) return [LL.menu.lookStandard(), LL.menu.lookSlim(), LL.menu.lookFish()][style - 1];
  return [LL.menu.lookStandard(), LL.menu.lookTwoTone()][style - 1];
}

/** The club decorations the picker offers, Random last */
export const CLUB_DECORATIONS: readonly number[] = [
  ClubDecoration.STANDARD, ClubDecoration.WHITE_HANDLE, ClubDecoration.STRIPES, ClubDecoration.BANDS,
  ClubDecoration.SINGLE, ClubDecoration.SPIRAL, ClubDecoration.GLITTER, ClubDecoration.RANDOM,
];

/** The name of a club decoration */
export function decorationName(LL: TranslationFunctions, decoration: number): string {
  switch (decoration) {
    case ClubDecoration.WHITE_HANDLE: return LL.menu.decorationWhiteHandle();
    case ClubDecoration.STRIPES: return LL.menu.decorationStripes();
    case ClubDecoration.BANDS: return LL.menu.decorationBands();
    case ClubDecoration.SINGLE: return LL.menu.decorationSingle();
    case ClubDecoration.SPIRAL: return LL.menu.decorationSpiral();
    case ClubDecoration.GLITTER: return LL.menu.decorationGlitter();
    case ClubDecoration.RANDOM: return LL.menu.lookRandom();
    default: return LL.menu.lookStandard();
  }
}
