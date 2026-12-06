import type { ReactNode } from 'react';
import { IconDownload } from '@tabler/icons-react';
import { Button } from '@/components/ui/button';
import { HowItWorksDialog } from '@/components/HowItWorksDialog';
import { useI18nContext } from '@/i18n/i18n-react';
import { usePatternLibrary } from '@/hooks/usePatternLibrary';
import { exportJuggleMaster, exportJuggleSaver } from '@/lib/patterns/export';
import type { TranslationFunctions } from '@/i18n/i18n-types';

// Kept in step with CREDITS and the Apple apps' About.swift
const AUTHORS: { name: string; role: (LL: TranslationFunctions) => string }[] = [
  { name: 'Per Johan Groland', role: LL => LL.about.roleJmlib() },
  { name: 'Ken Matsuoka', role: LL => LL.about.roleJuggleMaster() },
  { name: 'Brian Apps', role: LL => LL.about.roleJuggleSaver() },
  { name: 'Gary Briggs (Chunky Kibbles)', role: LL => LL.about.roleJmdlx() },
];

const CONTRIBUTORS = [
  'Barton Chittenden', 'Aidan Burns', 'Jorgen Cederlof', 'Paul Norton', 'Tim Gradwell',
  'Tom Davie (Scotch Tom)', 'Simon Elliston Ball', 'Arkanes', 'Greg Gilbert', 'catstar',
];

const JM_PATTERN_AUTHORS = [
  'Isaac Orr', 'Barton Chittenden (JMPatt)', 'JAG', 'Toshiyuki Mori', 'Paul Norton', 'Chunky Kibbles',
  'Tim Andrews', 'Ryuhan', 'Tom Davie',
];

const JS_PATTERN_AUTHORS = [
  'Isaac Orr', 'Greg Kennedy', 'Brian Apps', 'Matt Macauley', 'Matt Shacklady', 'Bendy Dan',
  'Bruce Tiemann', 'Guy Tavori', 'Steve Nagosky', 'JAG', 'Henrik Nilsson', 'Duncan Hoyle',
];

const PASSING_SOURCES = [
  "Madison Area Jugglers' Pattern Book (Michael Newton and the Madison Area Jugglers; madjugglers.com/majpatternbook; CC BY 3.0, creativecommons.org/licenses/by/3.0)",
  'Modern Club Passing (Christian Kästner; modernpassing.com; CC BY 4.0, creativecommons.org/licenses/by/4.0)',
  "Juggling Lab's pattern lists (Jack Boyce and the Juggling Lab contributors)", 'Juggloid',
  'Passing Patterns Compendium (Mark Weston)',
];

const COPYRIGHTS: ((LL: TranslationFunctions) => string)[] = [
  () => 'JuggleMaster 1.60 © 1995–1996 Ken Matsuoka',
  () => 'JuggleSaver, Juggler3D © 2005–2008 Brian Apps',
  () => 'jmlib © 2000–2008, 2025–2026 Per Johan Groland, © 2003 Gary Briggs',
  () => 'JMDlx © 2002–2008 Per Johan Groland, © 2003–2004 Gary Briggs',
  LL => `${LL.about.copyrightApps()} © 2025–2026 Per Johan Groland`,
  LL => `${LL.about.copyrightPatterns()} © 1999 Isaac Orr`,
  () => 'gltrackball © 2002, 2005 Jamie Zawinski; trackball © 1993, 1994 Silicon Graphics, Inc.',
];

function Section({ title, children }: { title: string; children: ReactNode }) {
  return (
    <section className="space-y-2">
      <h3 className="text-sm font-medium text-foreground">{title}</h3>
      {children}
    </section>
  );
}

// Hands text to the browser as a file to save
function save(text: string, file: string) {
  const url = URL.createObjectURL(new Blob([text], { type: 'text/plain' }));
  const a = document.createElement('a');
  a.href = url;
  a.download = file;
  a.click();
  // revoked once the browser has started the download
  setTimeout(() => { URL.revokeObjectURL(url); }, 1000);
}

export function AboutTabContent() {
  const { LL } = useI18nContext();
  const { library } = usePatternLibrary();
  const download = 'h-auto w-full justify-start py-1.5 text-xs';

  return (
    <div className="space-y-5 text-xs text-muted-foreground">
      <p>{LL.about.tagline()}</p>
      <HowItWorksDialog className={download} />

      <Section title={LL.about.authors()}>
        <ul className="space-y-1.5">
          {AUTHORS.map(a => (
            <li key={a.name}>
              <span className="text-foreground">{a.name}</span>
              <br />
              {a.role(LL)}
            </li>
          ))}
        </ul>
      </Section>

      <Section title={LL.about.contributors()}>
        <p>{LL.about.contributorsNote()}:</p>
        <p className="text-foreground">{CONTRIBUTORS.join(', ')}</p>
      </Section>

      <Section title={LL.about.patterns()}>
        <p>
          {LL.about.jmLibrary()} <span className="text-foreground">{JM_PATTERN_AUTHORS.join(', ')}</span>.
        </p>
        <p>
          {LL.about.jsLibrary()} <span className="text-foreground">{JS_PATTERN_AUTHORS.join(', ')}</span>.
        </p>
        <p>
          {LL.about.passingPatterns()} <span className="text-foreground">Per Johan Groland</span>.
        </p>
        <p>
          {LL.about.passingSources()} <span className="text-foreground">{PASSING_SOURCES.join('; ')}</span>.
          {' '}{LL.about.passingSourcesNote()}
        </p>
      </Section>

      <Section title={LL.about.libraryFiles()}>
        <p>{LL.about.libraryFilesNote()}:</p>
        <div className="grid gap-1">
          <Button variant="outline" size="sm" className={download} disabled={!library}
            onClick={() => { if (library) save(exportJuggleMaster(library), 'patterns.jm'); }}>
            <IconDownload /> {LL.about.exportJm()}
          </Button>
          <Button variant="outline" size="sm" className={download} disabled={!library}
            onClick={() => { if (library) save(exportJuggleSaver(library), 'moresites.txt'); }}>
            <IconDownload /> {LL.about.exportJs()}
          </Button>
          <Button variant="outline" size="sm" className={download} render={<a href="/patterns.jm" download="patterns-original.jm" />}>
            <IconDownload /> {LL.about.originalJm()}
          </Button>
          <Button variant="outline" size="sm" className={download} render={<a href="/moresites.txt" download="moresites-original.txt" />}>
            <IconDownload /> {LL.about.originalJs()}
          </Button>
        </div>
      </Section>

      <Section title={LL.about.copyright()}>
        <ul className="space-y-1">
          {COPYRIGHTS.map(c => c(LL)).map(c => <li key={c}>{c}</li>)}
        </ul>
        <p>{LL.about.license()}</p>
      </Section>
    </div>
  );
}
