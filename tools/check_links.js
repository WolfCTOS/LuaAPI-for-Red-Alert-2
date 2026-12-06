#!/usr/bin/env node
// Checks relative Markdown links in the repository.
// Usage: node tools/check_links.js .
//
// Fenced code blocks and inline code are ignored: they contain examples,
// not real links. External URLs and pure anchors are not checked (no network).

const fs = require('fs');
const path = require('path');

const root = process.argv[2] || '.';

function walk(dir, acc) {
  for (const entry of fs.readdirSync(dir, { withFileTypes: true })) {
    if (entry.name === '.git' || entry.name === 'node_modules') continue;
    const full = path.join(dir, entry.name);
    if (entry.isDirectory()) walk(full, acc);
    else if (entry.name.endsWith('.md')) acc.push(full);
  }
  return acc;
}

const files = walk(root, []);
const linkRe = /\[[^\]]*\]\(([^)\s]+)(?:\s+["'][^"']*["'])?\)/g;
let broken = 0;

for (const file of files) {
  const text = fs.readFileSync(file, 'utf8')
    .replace(/```[\s\S]*?```/g, '')
    .replace(/`[^`]*`/g, '');

  let match;
  while ((match = linkRe.exec(text))) {
    let target = match[1];
    if (/^(https?:|mailto:|#)/.test(target)) continue;
    target = target.split('#')[0];
    if (!target) continue;

    let decoded;
    try { decoded = decodeURIComponent(target); } catch { decoded = target; }

    const resolved = path.resolve(path.dirname(file), decoded);
    if (!fs.existsSync(resolved)) {
      broken++;
      console.log(`${path.relative(root, file)} -> ${target}`);
    }
  }
}

if (broken > 0) {
  console.error(`\n${broken} broken relative link(s).`);
  process.exit(1);
}

console.log(`OK: ${files.length} Markdown files, all relative links resolve.`);
