#!/usr/bin/env node
/*
 * messages.yml + assistedMessages.yml -> NSIS LangString dosyaları üretir.
 * electron-builder'ın out/targets/nsis/nsisLang.js mantığının birebir kopyası,
 * fakat yalnızca TR (1055) ve EN (1033) dilleri için.
 *
 * Kullanım:
 *   node regen_nsis_messages.js [js-yaml-dizini]
 *
 * js-yaml varsayılan olarak komşu gorev-panosu projesinin node_modules'ünden
 * okunur (salt okunur). Üretilen dosyalar:
 *   nsis-templates/generated/messages.nsh
 *   nsis-templates/generated/assistedMessages.nsh
 */
"use strict";

const fs = require("fs");
const path = require("path");

// Varsayılan: komşu gorev-panosu projesinin node_modules'ü (salt okunur).
const jsYamlDir =
  process.argv[2] || path.join(__dirname, "..", "..", "gorev-panosu", "node_modules");
const yaml = require(path.join(jsYamlDir, "js-yaml"));

const TEMPLATES = path.join(__dirname, "nsis-templates");
const OUT_DIR = path.join(TEMPLATES, "generated");

// electron-builder: out/util/langs.js -> lcid
const LCID = { en_US: 1033, tr_TR: 1055 };
const INCLUDED = ["en_US", "tr_TR"];

// electron-builder: out/util/langs.js -> toLangWithRegion (yalnızca gerekenler)
function toLangWithRegion(lang) {
  if (lang.includes("_")) return lang;
  const lower = lang.toLowerCase();
  const map = { en: "en_US", tr: "tr_TR" };
  return map[lower] || `${lower}_${lower.toUpperCase()}`;
}

// electron-builder: nsisLang.js -> computeCustomMessageTranslations
function convert(messageId, translations) {
  const lines = [];
  const seen = new Set();
  for (const lang of Object.keys(translations)) {
    const lw = toLangWithRegion(lang);
    if (!INCLUDED.includes(lw)) continue;
    let value = String(translations[lang]);
    // gerçek yeni satırları NSIS karşılığına çevir (electron-builder ile aynı)
    value = value.replace(/\r\n|\r|\n/g, "$\\r$\\n");
    // olası çift tırnakları güvenli kaçışla (en/tr değerlerinde yok — önlem)
    value = value.replace(/"/g, '$\\"');
    lines.push(`LangString ${messageId} ${LCID[lw]} "${value}"`);
    seen.add(lw);
  }
  // eksik diller için İngilizce varsayılan (isMultiLang dalı)
  const fallback = String(translations.en).replace(/\r\n|\r|\n/g, "$\\r$\\n").replace(/"/g, '$\\"');
  for (const lw of INCLUDED) {
    if (!seen.has(lw)) lines.push(`LangString ${messageId} ${LCID[lw]} "${fallback}"`);
  }
  return lines;
}

function generate(srcFile, outName) {
  const data = yaml.load(fs.readFileSync(srcFile, "utf8"));
  const out = [
    "; ============================================================================",
    `; ${outName} — OTOMATIK ÜRETILDI, ELLE DÜZENLEMEYİN.`,
    `; Kaynak: ${path.basename(srcFile)} (electron-builder şablonu)`,
    "; Yeniden üretmek için: node regen_nsis_messages.js",
    "; ============================================================================",
    "",
  ];
  for (const messageId of Object.keys(data)) {
    out.push(...convert(messageId, data[messageId]));
  }
  out.push("");
  const target = path.join(OUT_DIR, outName);
  // UTF-8 BOM ile yaz (makensis her koşulda doğru okusun)
  fs.writeFileSync(target, "\uFEFF" + out.join("\r\n"), { encoding: "utf8" });
  console.log(`yazıldı: ${target} (${Object.keys(data).length} LangString)`);
}

fs.mkdirSync(OUT_DIR, { recursive: true });
generate(path.join(TEMPLATES, "messages.yml"), "messages.nsh");
generate(path.join(TEMPLATES, "assistedMessages.yml"), "assistedMessages.nsh");
