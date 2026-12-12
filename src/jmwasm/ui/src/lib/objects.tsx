import type { ReactNode } from 'react';
import { IconBallSegmented, IconClub, IconFish, IconObjectsDefault, IconRing } from '@/components/ObjectIcons';
import { ClubDecoration, ObjectType } from '@/constants/jmlib';
import type { TranslationFunctions } from '@/i18n/i18n-types';
import type { ObjectName } from '@/lib/patterns/types';

/** The kinds of object the picker offers, each with its looks (a club's are its styles): its standard one first,
 * Random last */
export const OBJECT_KINDS: readonly { kind: number; looks: readonly number[] }[] = [
  {
    kind: ObjectType.BALL,
    looks: [ObjectType.BALL, ObjectType.BALL_SOLID, ObjectType.BEANBAG, ObjectType.STAGE_BALL, ObjectType.SILICONE_BALL,
      ObjectType.RANDOM_BALL],
  },
  { kind: ObjectType.CLUB, looks: [ObjectType.CLUB, ObjectType.SLIM_CLUB, ObjectType.FISH, ObjectType.RANDOM_CLUB] },
  { kind: ObjectType.RING, looks: [ObjectType.RING, ObjectType.RING_TWO_TONE, ObjectType.RANDOM_RING] },
];

/** The kinds the picker offers, with DEFAULT (the site's own objects) first when the site has them */
export function kindsOffered(ownObjects: boolean): number[] {
  return [...(ownObjects ? [ObjectType.DEFAULT] : []), ...OBJECT_KINDS.map(k => k.kind)];
}

/** The kind of an object type (BALL, CLUB or RING), or DEFAULT for the site's own objects */
export function objectKind(type: number): number {
  return OBJECT_KINDS.find(k => k.looks.includes(type))?.kind ?? ObjectType.DEFAULT;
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

/** The name of an object type's look */
export function lookName(LL: TranslationFunctions, type: number): string {
  switch (type) {
    case ObjectType.BALL_SOLID: return LL.menu.lookSolid();
    case ObjectType.BEANBAG: return LL.menu.lookBeanbag();
    case ObjectType.STAGE_BALL: return LL.menu.lookStage();
    case ObjectType.SILICONE_BALL: return LL.menu.lookSilicone();
    case ObjectType.SLIM_CLUB: return LL.menu.lookSlim();
    case ObjectType.FISH: return LL.menu.lookFish();
    case ObjectType.RING_TWO_TONE: return LL.menu.lookTwoTone();
    case ObjectType.RANDOM_BALL: case ObjectType.RANDOM_CLUB: case ObjectType.RANDOM_RING: return LL.menu.lookRandom();
    default: return LL.menu.lookStandard();
  }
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
