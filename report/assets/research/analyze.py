"""Summarize measured frame times and recreate the editable TikZ plots."""
from pathlib import Path
import collections, csv, hashlib, json, math, statistics

assets = Path(__file__).resolve().parent
root = assets.parents[2]
build = root / 'tmp/research-draw-manager'
build.mkdir(parents=True, exist_ok=True)
figures = root / 'report/assets/figures/research'
figures.mkdir(parents=True, exist_ok=True)
raw = assets / 'measurements.csv'
metadata = json.loads((assets / 'environment.json').read_text())
if metadata.get('method') != 'DrawManager::draw() with FrameReceiver, no Qt image transfer' or metadata.get('measurements_sha256') != hashlib.sha256(raw.read_bytes()).hexdigest():
    raise ValueError('Raw results do not match the current DrawManager experiment')
rows = list(csv.DictReader(raw.open()))
configurations = {(n, s, s // 2) for n in [0, 1, 4, 8, 16, 24] for s in [16, 32, 64, 128]}
expected = {(r, n, s, t, f) for r in [1, 2, 3] for n, s, t in configurations for f in range(50)}
seen = set()
groups = collections.defaultdict(list)
for row in rows:
    key = tuple(int(row[k]) for k in ['round', 'planets', 'slices', 'stacks', 'frame'])
    value = float(row['time_ms'])
    if key not in expected or key in seen or not math.isfinite(value) or value <= 0:
        raise ValueError(f'Invalid or duplicated measurement: {row}')
    seen.add(key)
    groups[key[1:4]].append(value)
if seen != expected:
    raise ValueError(f'Missing measurements: {len(expected - seen)}')
summary = {}
for (n, s, t), times in sorted(groups.items()):
    assert len(times) == 150
    summary[n, s] = dict(mean=statistics.mean(times))
with (build / 'summary.csv').open('w', newline='') as stream:
    writer = csv.writer(stream)
    writer.writerow(['planets', 'slices', 'stacks', 'frames', 'mean_ms'])
    for (n, s), values in summary.items():
        writer.writerow([n, s, s // 2, 150, f"{values['mean']:.9f}"])
(build / 'validation-results.json').write_text(json.dumps({
    'method': 'DrawManager::draw() with FrameReceiver',
    'raw_sha256': hashlib.sha256(raw.read_bytes()).hexdigest(),
    'measured_records': len(rows), 'configurations': len(groups),
    'series_per_configuration': 3, 'measured_frames_per_series': 50,
    'missing_records': 0, 'duplicate_records': 0, 'invalid_records': 0,
    'averaging': 'arithmetic mean over all 150 frame durations',
    'report_configurations': 20,
}, indent=2) + '\n')

counts = [1, 4, 8, 16, 24]
meshes = [16, 32, 64, 128]
styles = ['solid', 'dash pattern=on 6pt off 2.5pt',
          'dash pattern=on 2pt off 2pt', 'dash pattern=on 6pt off 2pt on 1pt off 2pt']
colors = ['0072B2', 'D55E00', '008060', 'AA4499']

def marker(x, y, kind):
    if kind == 0: return rf'\filldraw[fill=white,draw=series{kind},line width=.85pt] ({x:.3f},{y:.3f}) circle (1.05);'
    if kind == 1: return rf'\filldraw[fill=white,draw=series{kind},line width=.85pt] ({x-1.05:.3f},{y-1.05:.3f}) rectangle ({x+1.05:.3f},{y+1.05:.3f});'
    if kind == 2: return rf'\filldraw[fill=white,draw=series{kind},line width=.85pt] ({x:.3f},{y+1.2:.3f}) -- ({x-1.15:.3f},{y-.9:.3f}) -- ({x+1.15:.3f},{y-.9:.3f}) -- cycle;'
    return rf'\filldraw[fill=white,draw=series{kind},line width=.85pt] ({x:.3f},{y+1.2:.3f}) -- ({x+1.2:.3f},{y:.3f}) -- ({x:.3f},{y-1.2:.3f}) -- ({x-1.2:.3f},{y:.3f}) -- cycle;'

ymax = max(10, math.ceil(max(summary[n, s]['mean'] for n in counts for s in meshes) / 10) * 10)
for metric, filename, ylabel in [('mean', 'mean-time', 'Среднее время, мс')]:
    lines = [r'\begin{tikzpicture}[x=1mm,y=.75mm,font=\normalfont\fontsize{12}{14}\selectfont]',
             r'\path[use as bounding box] (0,-11) rectangle (165,80);']
    lines += [rf'\definecolor{{series{k}}}{{HTML}}{{{color}}}' for k, color in enumerate(colors)]
    for tick in range(0, ymax + 1, 10):
        y = 10 + tick / ymax * 58
        lines += [rf'\draw[gray!25,line width=.3pt] (16,{y:.3f}) -- (160,{y:.3f});',
                  rf'\node[anchor=east,inner sep=2pt] at (15,{y:.3f}) {{{tick}}};']
    for tick in counts:
        x = 16 + tick / 24 * 144
        lines += [rf'\draw[black!60,line width=.5pt] ({x:.3f},10) -- ({x:.3f},8.8);',
                  rf'\node[anchor=north,inner sep=2pt] at ({x:.3f},9) {{{tick}}};']
    lines += [r'\draw[black!70,line width=.6pt] (16,68) -- (16,10) -- (160,10);',
              rf'\node[anchor=west,inner sep=0pt] at (16,77) {{{ylabel}}};',
              r'\node[anchor=north,inner sep=0pt] at (88,-2) {Количество планет, $N$};']
    for kind, s in enumerate(meshes):
        points = [(16 + n / 24 * 144, 10 + summary[n, s][metric] / ymax * 58) for n in counts]
        lines.append('\\draw[line width=1.3pt,draw=series' + str(kind) + ',' + styles[kind] + '] ' + ' -- '.join(f'({x:.3f},{y:.3f})' for x, y in points) + ';')
        for x, y in points: lines.append(marker(x, y, kind))
    lines.append(r'\fill[white] (20,41) rectangle (68,67);')
    for kind, s in enumerate(meshes):
        y = 62.5 - kind * 6
        lines += [rf'\draw[line width=1.3pt,draw=series{kind},{styles[kind]}] (23,{y}) -- (36,{y});', marker(29.5, y, kind),
                  rf'\node[anchor=west,inner sep=0pt] at (40,{y}) {{$ {s}\times{s//2} $}};']
    lines.append(r'\end{tikzpicture}')
    (figures / (filename + '.tex')).write_text('\n'.join(lines) + '\n')

# Generate tables into the research section, retaining the existing document table style.
def number(value): return f'{value:.2f}'.replace('.', ',')
tables = []
columns = r'|P{\dimexpr.20\linewidth-2\tabcolsep-1.2\arrayrulewidth\relax}|P{\dimexpr.20\linewidth-2\tabcolsep-1.2\arrayrulewidth\relax}|P{\dimexpr.20\linewidth-2\tabcolsep-1.2\arrayrulewidth\relax}|P{\dimexpr.20\linewidth-2\tabcolsep-1.2\arrayrulewidth\relax}|P{\dimexpr.20\linewidth-2\tabcolsep-1.2\arrayrulewidth\relax}|'
for metric, label, title in [('mean', 'mean', 'Среднее время формирования изображения, мс')]:
    tables += [r'\begin{table}[H]', r'    \centering', r'    \rpztableformat',
               '    \\caption{' + title + '}', '    \\label{tab:research-' + label + '}',
               r'    \begin{tabular}{' + columns + '}', r'    \hline',
               r'    \centering $N$ & \centering $16\times8$ & \centering $32\times16$ & \centering $64\times32$ & \centering\arraybackslash $128\times64$ \\', r'    \hline']
    for n in counts:
        cells = [str(n)] + [number(summary[n, s][metric]) for s in meshes]
        tables += ['    ' + ' & '.join(r'\centering ' + c if i < 4 else r'\centering\arraybackslash ' + c for i, c in enumerate(cells)) + r' \\', r'    \hline']
    tables += [r'    \end{tabular}', r'\end{table}', '']
section = root / 'report/sections/research/performance.tex'
text = section.read_text()
begin = r'\begin{table}[H]'
end = r'\end{table}'
i = text.index(begin)
j = text.index(end, i) + len(end)
text = text[:i] + '\n'.join(tables).rstrip('\n') + text[j:]
section.write_text(text)
print('Validated all 3600 measurements; summarized 24 configurations and generated the 20-configuration report.')
