#!/usr/bin/env node
/* Сборка всех программ репозитория: C и C++, консольные и с графикой.
 *
 * Использование:
 *   node scripts/build-all.js                    # собрать всё в build/
 *   node scripts/build-all.js --only=std         # только консольные программы
 *   node scripts/build-all.js --only=graphics    # только программы с SFML/CSFML
 *   node scripts/build-all.js --list             # показать разбор файлов
 *   node scripts/build-all.js --dry-run          # показать команды
 *
 * Переменные окружения:
 *   CC, CXX       компиляторы (по умолчанию cc и c++)
 *   SFML_PREFIX   корень установки SFML/CSFML; иначе ищется в Homebrew
 *   BUILD_DIR     каталог для бинарников (по умолчанию build)
 *
 * Классификация — по заголовкам: файл с #include <SFML/…> или <CSFML/…>
 * собирается с соответствующей библиотекой, остальные — только со
 * стандартной библиотекой. shell_sort.c проверяет наличие заголовков
 * через __has_include и сам переключается на консольный режим.
 */
'use strict';
const fs = require('fs');
const path = require('path');
const { spawnSync } = require('child_process');

const root = path.resolve(__dirname, '..');
const argv = process.argv.slice(2);

const opt = (name) => {
    const hit = argv.find((a) => a === `--${name}` || a.startsWith(`--${name}=`));
    if (hit === undefined) return undefined;
    const eq = hit.indexOf('=');
    return eq < 0 ? true : hit.slice(eq + 1);
};

if (opt('help') !== undefined) {
    const head = fs.readFileSync(__filename, 'utf8').split('*/')[0].replace(/^\/\*|^ \* ?/gm, '');
    console.log(head.split('\n').filter((l, i) => !(i === 0 && l.startsWith('#!'))).join('\n').trimEnd());
    process.exit(0);
}

const only = opt('only');
if (only !== undefined && only !== 'std' && only !== 'graphics') {
    console.error('✗ --only принимает только std или graphics');
    process.exit(2);
}
const dryRun = opt('dry-run') !== undefined;
const listOnly = opt('list') !== undefined;

const outDir = path.resolve(root, process.env.BUILD_DIR || 'build');
const cc = process.env.CC || 'cc';
const cxx = process.env.CXX || 'c++';

/* ---------------------------------------------------------------- разбор */

function walk(dir, acc) {
    for (const entry of fs.readdirSync(dir, { withFileTypes: true })) {
        if (entry.name === '.git' || entry.name === 'build') continue;
        const p = path.join(dir, entry.name);
        if (entry.isDirectory()) walk(p, acc);
        else if (/\.(c|cpp)$/.test(entry.name)) acc.push(p);
    }
    return acc;
}

const sources = walk(root, []).sort();
const GRAPHICS = /#include\s*<(C)?SFML\//;

const files = sources.map((file) => {
    const isC = file.endsWith('.c');
    const graphics = GRAPHICS.test(fs.readFileSync(file, 'utf8'));
    return { file, rel: path.relative(root, file), isC, graphics };
});

/* ------------------------------------------------------------ настройки */

function detectPrefix() {
    if (process.env.SFML_PREFIX) return process.env.SFML_PREFIX;
    if (process.platform === 'darwin') {
        const brew = spawnSync('brew', ['--prefix'], { encoding: 'utf8' });
        if (brew.status === 0 && brew.stdout.trim()) return brew.stdout.trim();
        return fs.existsSync('/opt/homebrew') ? '/opt/homebrew' : '/usr/local';
    }
    return '/usr';
}

const prefix = detectPrefix();
const prefixInclude = path.join(prefix, 'include');
const prefixLib = path.join(prefix, 'lib');
/* /usr — стандартный путь компилятора, флаги для него не нужны */
const customPrefix = prefix !== '/usr' && fs.existsSync(prefixLib);

function graphicsFlags(isC) {
    const flags = [];
    if (customPrefix) {
        if (fs.existsSync(prefixInclude)) flags.push(`-I${prefixInclude}`);
        flags.push(`-L${prefixLib}`);
        if (process.platform !== 'darwin') flags.push(`-Wl,-rpath,${prefixLib}`);
    }
    const lib = isC ? 'csfml' : 'sfml';
    flags.push(`-l${lib}-graphics`, `-l${lib}-window`, `-l${lib}-system`);
    return flags;
}

function commandFor(f) {
    const compiler = f.isC ? cc : cxx;
    const flags = [
        f.isC ? '-std=c11' : '-std=c++17',
        '-Wall',
        '-Wextra',
        f.rel,
        '-o',
        path.join(outDir, f.rel.replace(/[\\/]/g, '_').replace(/\.(c|cpp)$/, '')),
        '-lm',
    ];
    if (f.graphics) flags.push(...graphicsFlags(f.isC));
    /* iconv в glibc входит в libc, в macOS требует отдельной библиотеки */
    if (process.platform === 'darwin') flags.push('-liconv');
    return [compiler, flags];
}

/* ------------------------------------------------------------------ запуск */

if (listOnly) {
    for (const f of files) {
        if (only === 'std' && f.graphics) continue;
        if (only === 'graphics' && !f.graphics) continue;
        const kind = f.graphics ? 'графика' : 'консоль';
        const lang = f.isC ? 'C  ' : 'C++';
        console.log(`${lang}  ${kind.padEnd(8)}  ${f.rel}`);
    }
    const shown = files.filter(
        (f) => !((only === 'std' && f.graphics) || (only === 'graphics' && !f.graphics))
    );
    console.log(`\nПоказано: ${shown.length} из ${files.length} (с графикой: ${shown.filter((f) => f.graphics).length})`);
    process.exit(0);
}

const selected = files.filter((f) => {
    if (only === 'std') return !f.graphics;
    if (only === 'graphics') return f.graphics;
    return true;
});

if (selected.length === 0) {
    console.log('Нет файлов для сборки.');
    process.exit(0);
}

if (!dryRun) fs.mkdirSync(outDir, { recursive: true });

let failed = 0;
for (const f of selected) {
    const [compiler, flags] = commandFor(f);
    const cmd = `${compiler} ${flags.map((x) => (/\s/.test(x) ? JSON.stringify(x) : x)).join(' ')}`;
    if (dryRun) {
        console.log(cmd);
        continue;
    }
    const res = spawnSync(compiler, flags, { cwd: root, encoding: 'utf8' });
    if (res.status === 0) {
        console.log('✓ ' + f.rel);
    } else {
        failed++;
        console.log('✗ ' + f.rel);
        const log = ((res.stderr || '') + (res.stdout || '')).trim();
        if (log) console.log(log.split('\n').map((l) => '    ' + l).join('\n'));
    }
}

if (dryRun) process.exit(0);

const label = only === 'std' ? 'консольные' : only === 'graphics' ? 'с графикой' : 'всего';
console.log(`\nСобрано (${label}): ${selected.length - failed} из ${selected.length}, ошибок: ${failed}`);
if (failed) console.log(`Компилятор: ${cc} / ${cxx}, SFML: ${prefix}`);
process.exit(failed ? 1 : 0);
