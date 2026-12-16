#!/usr/bin/env python3
"""Writes the app's strings (res/values/strings.xml and res/values-nb/strings.xml) from the Apple apps' string
catalog, so that both word everything the same: run it from src/jmandroid after the catalog changes. A key
"menu.tabSite" is R.string.menu_tabSite."""
import json
import os
import re
from xml.sax.saxutils import escape

CATALOG = '../jmapple/JugglerKit/Resources/Localizable.xcstrings'
LANGUAGES = {'en': 'values', 'nb': 'values-nb'}
SPECIFIER = re.compile(r'%(?:(\d+)\$)?(lld|ld|d|@|\.\d+f|f)')


def android(text):
    """A catalog string as Android writes it: numbered specifiers, and its quotes escaped."""
    count = 0

    def specifier(match):
        nonlocal count
        count += 1
        kind = {'lld': 'd', 'ld': 'd', '@': 's'}.get(match.group(2), match.group(2))
        return f'%{match.group(1) or count}${kind}'

    text = SPECIFIER.sub(specifier, text)
    text = escape(text).replace('\\', '\\\\').replace("'", "\\'").replace('"', '\\"').replace('\n', '\\n')
    if text[:1] in '@?':
        text = '\\' + text
    return text, count


def main():
    strings = json.load(open(CATALOG, encoding='utf-8'))['strings']
    for language, folder in LANGUAGES.items():
        lines = [
            '<?xml version="1.0" encoding="utf-8"?>',
            '<!-- Written by scripts/strings.py from the Apple apps\' string catalog: do not edit -->',
            '<resources xmlns:tools="http://schemas.android.com/tools" tools:ignore="UnusedResources,TypographyDashes,TypographyEllipsis,TypographyOther,PluralsCandidate">',
        ]
        for key in sorted(strings):
            unit = strings[key].get('localizations', {}).get(language, {}).get('stringUnit')
            if not unit:
                continue
            text, count = android(unit['value'])
            plain = ' formatted="false"' if count == 0 and '%' in text else ''
            lines.append(f'    <string name="{key.replace(".", "_")}"{plain}>{text}</string>')
        lines.append('</resources>')
        path = os.path.join('app/src/main/res', folder, 'strings.xml')
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, 'w', encoding='utf-8') as out:
            out.write('\n'.join(lines) + '\n')


if __name__ == '__main__':
    main()
