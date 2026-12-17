"""Generate the web menu catalogue from the firmware's ordering and labels."""
import argparse
import json
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]


def generate():
    source = (ROOT / 'src/app/app.c').read_text(encoding='utf-8')
    source = re.sub(r'/\*.*?\*/', '', source, flags=re.S)

    def array(name):
        return re.search(r'\b' + name + r'\[[^]]*\]\s*=\s*\{(.*?)\};', source, re.S)[1]

    def names(body):
        return re.findall(r'"([^"]+)"', body)

    def ids(body):
        return re.findall(r'\bM_\w+\b', body)

    base_ids = ids(re.search(r'enum\s*\{\s*(M_AB\b.*?)\bM_SET0\s*\}', source, re.S)[1])
    labels = dict(zip(base_ids, names(array('MENU_NAMES')), strict=True))
    index = 0
    for explicit, label in re.findall(
        r'^\s*(?:\[(\d+)\]\s*=\s*)?(?:CHOICES|NUMBER|BUTTON)\("([^"]+)"', array('SET_ITEMS'), re.M
    ):
        index = int(explicit) if explicit else index
        labels[f'SI({index})'] = label
        index += 1
    for alias, index in re.findall(r'^#define (M_\w+)\s+\(M_SET0 \+ (\d+)\)', source, re.M):
        labels[alias] = labels[f'SI({index})']
    for alias, call in re.findall(r'^#define (M_\w+)\s+(SI\(\d+\))', source, re.M):
        labels[alias] = labels[call]
    labels.update(re.findall(r'EXTRA_ITEM\((M_\w+)\)\s*=\s*\w+\("([^"]+)"', array('EXTRA_ITEMS')))
    labels.update(re.findall(r'case (M_\w+):\s*return "([^"]+)";', re.search(
        r'static const char \*menu_name\(int i\)(.*?)\n}', source, re.S)[1]))
    labels['M_STAR_PRESS'] = re.search(r'STAR_PRESS_ITEM\s*=\s*BUTTON\("([^"]+)"', source)[1]
    labels['M_MW_AUTO'] = re.search(r'MW_AUTO_ITEM\s*=\s*NUMBER\("([^"]+)"', source)[1]
    sql_definitions = source[source.index('#define M_SQL_PROFILE'):source.index('#define M_SQL_ADV')]
    sql_ids = re.findall(r'^#define (M_\w+)', sql_definitions, re.M)
    labels.update(zip(sql_ids, re.findall(r'\w+\("([^"]+)"', array('RX_SQL_ITEMS')), strict=True))

    local = set(ids(re.search(r'static bool is_setting\(int id\).*?switch \(id\)(.*?)return false;', source, re.S)[1]))
    extras = {'APPS': [], 'BLUETOOTH': []}
    for bluetooth, label in re.findall(r'\{\s*X_\w+,\s*([01]),\s*\w+,\s*"([^"]+)"', array('EXTRA')):
        extras['BLUETOOTH' if bluetooth == '1' else 'APPS'].append([label, False])

    menu = []
    for section, name, items, bluetooth in re.findall(
        r'\[(SEC_\w+)\]\s*=\s*\{\s*"([^"]+)",\s*(\w+),[^,]+,\s*([01])\s*}', array('SECTIONS')
    ):
        if section == 'SEC_MENU_OPTIONS':
            continue  # Keypad-only links to existing settings, not another settings category.
        items = 'SEC_BT' if bluetooth == '1' else items
        rows = []
        if items != '0':
            for key in re.findall(r'\bM_\w+\b|\bSI\(\d+\)', array(items)):
                # The last three System items are hidden behind the advanced menu on the radio.
                if key not in {'M_REGION', 'M_TXLOCK', 'M_PCINST'}:
                    rows.append([labels[key], key in local])
        menu.append([name, rows + extras.get(name, [])])
    menu.insert(next(i for i, section in enumerate(menu) if section[0] == 'BUTTON MAP'), ['ABOUT', []])
    body = ',\n'.join('  ' + json.dumps(section, ensure_ascii=False) for section in menu)
    return '// Generated from src/app/app.c by web/tools/mkradiomenu.py.\nexport default [\n' + body + ',\n];\n'


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--check', action='store_true')
    args = parser.parse_args()
    output = ROOT / 'web/lib/radio-menu.js'
    expected = generate()
    if args.check:
        if output.read_text(encoding='utf-8') != expected:
            parser.exit(1, 'Run python web/tools/mkradiomenu.py to update the web menu.\n')
    else:
        output.write_text(expected, encoding='utf-8')
