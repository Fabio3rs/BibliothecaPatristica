// Citação do leitor: localização impressa, referência e texto selecionado.
import { repairLineBreakHyphens } from './ocr-text.mjs';

const SERIES = {
  PG: { title: 'Patrologia Graeca', editor: 'J.-P. Migne', editorAbnt: 'MIGNE, J.-P.', editorMark: 'Ed.' },
  PL: { title: 'Patrologia Latina', editor: 'J.-P. Migne', editorAbnt: 'MIGNE, J.-P.', editorMark: 'Ed.' },
  PO: { title: 'Patrologia Orientalis', editor: 'R. Graffin & F. Nau', editorAbnt: 'GRAFFIN, R.; NAU, F.', editorMark: 'Eds.' },
};

export const CITATION_STYLES = ['short', 'abnt', 'apa', 'chicago'];

function clean(value) {
  return String(value ?? '').replace(/\s+/g, ' ').trim();
}

/** PG059 → { collection: 'PG', number: '59' }; PG007.01 → '7/1'. */
export function parseVolumeId(volumeId) {
  const match = /^(PG|PL|PO)0*(\d+)(?:[.-]0*(\d+))?$/.exec(String(volumeId || ''));
  if (!match) return { collection: '', number: '', label: String(volumeId || '') };
  const number = match[3] ? `${match[2]}/${match[3]}` : match[2];
  return { collection: match[1], number, label: `${match[1]} ${number}` };
}

/** Número impresso na página do PDF, ou null quando o mapa não o conhece. */
export function printedPage(map, pdfPage) {
  const value = map?.numbers?.[pdfPage - map.first_page];
  if (!value) return null;
  return {
    unit: map.unit,
    first: value,
    last: map.unit === 'column' ? value + 1 : value,
    inferred: (map.inferred || []).includes(pdfPage),
  };
}

/**
 * Lado de um bloco na página: 'left', 'right' ou 'both'.
 * As coordenadas do OCR são normalizadas em 0–1000; as raras exceções usam a
 * maior abscissa da página.
 */
export function blockSide(bbox, pageWidth = 1000) {
  if (!bbox) return 'both';
  const width = pageWidth > 1050 ? pageWidth : 1000;
  const middle = width / 2;
  const tolerance = width * 0.08;
  const [left, , right] = bbox;
  if (left < middle - tolerance && right > middle + tolerance) return 'both';
  return (left + right) / 2 < middle ? 'left' : 'right';
}

/** Restringe as colunas da página às dos blocos citados. */
export function narrowToSides(printed, sides) {
  if (!printed || printed.unit !== 'column' || !sides.length) return printed;
  if (sides.every((side) => side === 'left')) return { ...printed, last: printed.first };
  if (sides.every((side) => side === 'right')) return { ...printed, first: printed.last };
  return printed;
}

export function formatLocator(printed, pdfPage, pdfPageTemplate, { bareColumn = false } = {}) {
  if (!printed) return pdfPageTemplate.replace('{page}', String(pdfPage));
  const range = printed.first === printed.last ? `${printed.first}` : `${printed.first}–${printed.last}`;
  if (printed.unit === 'page') return `p. ${range}`;
  return bareColumn ? range : `col. ${range}`;
}

/** Autor extraído automaticamente; vazio quando é um "não identificado" ou afim. */
export function citableAuthor(value) {
  const author = clean(value).replace(/\*/g, '');
  if ((author.match(/\p{L}/gu) || []).length < 3 || author.length > 90) return '';
  if (/(?:^|[^\p{L}])(?:não|nao|not|unknown|desconhecid\p{L}*|indeterminad\p{L}*|an[oôó]nim\p{L}*|anonymous|sem autor|v[áa]rios|diversos|colet[âa]nea)(?![\p{L}])/iu.test(author)) return '';
  return author;
}

/** Obra; vazia quando o campo só descreve o próprio volume da Patrologia. */
export function citableWork(value) {
  const work = clean(value).replace(/\*/g, '').replace(/^P[GLO]\s?\d+(?:[.,]\d+)?\s*[—–:-]\s*/i, '').replace(/[.\s]+$/, '');
  if ((work.match(/\p{L}/gu) || []).length < 3) return '';
  if (/^(?:patrologi|P[GLO]\s?\d)/i.test(work)) return '';
  if (/(?:não|nao) (?:foi )?(?:identificad|determinad|especificad)|desconhecid|unknown/i.test(work)) return '';
  return work;
}

/** Endereço estável da página, sem termo destacado nem modo de exibição. */
export function canonicalPageUrl(href, volumeId, pdfPage) {
  const url = new URL(href);
  url.hash = '';
  url.search = new URLSearchParams({ doc: volumeId, page: String(pdfPage) }).toString();
  return url.toString();
}

function sentences(parts) {
  return parts.map(clean).filter(Boolean).map((part) => (/[.!?]$/.test(part) ? part : `${part}.`)).join(' ');
}

/**
 * strings: { pdfPage, source, availableAt, accessedOn }
 * O ano do volume não consta dos dados e por isso não é inventado aqui.
 */
export function formatReference(style, { volumeId, pdfPage, printed, author, work, url, accessDate, strings }) {
  const volume = parseVolumeId(volumeId);
  const series = SERIES[volume.collection];
  if (style === 'short' || !series) {
    return `${volume.label}, ${formatLocator(printed, pdfPage, strings.pdfPage, { bareColumn: true })}`;
  }
  const locator = formatLocator(printed, pdfPage, strings.pdfPage);
  const by = citableAuthor(author);
  const title = citableWork(work);
  if (style === 'abnt') {
    return sentences([
      by.toLocaleUpperCase(),
      title,
      `${title ? 'In: ' : ''}${series.editorAbnt} (ed.)`,
      series.title,
      `v. ${volume.number}, ${locator}`,
      `${strings.availableAt}: ${url}`,
      `${strings.accessedOn}: ${accessDate}`,
    ]);
  }
  if (style === 'apa') {
    const container = `${series.editor} (${series.editorMark}), ${series.title} (Vol. ${volume.number}, ${locator})`;
    const head = by ? [by, '(n.d.)', title] : [title, '(n.d.)'];
    return `${sentences([...head, `${title ? 'In ' : ''}${container}`, strings.source])} ${url}`;
  }
  const container = `${series.title}, ed. ${series.editor}, vol. ${volume.number}, ${locator}`;
  return `${sentences([
    by,
    title ? `“${title}.” In ${container}` : container,
    strings.source,
    `${strings.accessedOn} ${accessDate}`,
  ])} ${url}`;
}

/** Junta trechos de blocos: refaz hifenização e tira chamadas de nota [sup]. */
export function joinQuote(parts) {
  return clean(
    repairLineBreakHyphens(parts.map((part) => String(part || '').trim()).filter(Boolean).join('\n'))
      .replace(/\s*\[(sup|sub)\][\s\S]*?\[\/\1\]/gi, '')
      .replace(/\[\/?(?:sup|sub|i|b|linha|rodape)\]/gi, ''),
  );
}

export function formatQuote(text, reference, style) {
  return style === 'short' ? `«${text}» (${reference})` : `«${text}»\n\n${reference}`;
}

/**
 * Lê a seleção dentro de `root`. Cada bloco renderizado traz data-ocr-block e
 * seu texto fica em [data-ocr-text]; rótulos e botões ficam de fora.
 */
export function readSelection(selection, root) {
  if (!selection || selection.isCollapsed || !selection.rangeCount || !root) return null;
  const range = selection.getRangeAt(0);
  if (!root.contains(range.commonAncestorContainer)) return null;
  const document = root.ownerDocument;
  let blocks = [];
  for (const element of root.querySelectorAll('[data-ocr-text]')) {
    if (!range.intersectsNode(element)) continue;
    const block = element.closest('[data-ocr-block]');
    if (!block) continue;
    const paragraphs = element.querySelectorAll('p');
    const parts = [];
    for (const node of paragraphs.length ? paragraphs : [element]) {
      if (!range.intersectsNode(node)) continue;
      const part = document.createRange();
      part.selectNodeContents(node);
      if (range.compareBoundaryPoints(Range.START_TO_START, part) > 0) part.setStart(range.startContainer, range.startOffset);
      if (range.compareBoundaryPoints(Range.END_TO_END, part) < 0) part.setEnd(range.endContainer, range.endOffset);
      const text = part.toString();
      if (text.trim()) parts.push(text);
    }
    if (parts.length) blocks.push({ index: Number(block.dataset.ocrBlock), type: block.dataset.blockType, parts });
  }
  // Uma seleção que atravessa colunas não deve levar cabeçalho e rodapé juntos.
  if (blocks.length > 1) {
    const body = blocks.filter((block) => !['cabecalho', 'rodape'].includes(block.type));
    if (body.length) blocks = body;
  }
  const text = joinQuote(blocks.flatMap((block) => block.parts));
  return text ? { text, blocks: blocks.map((block) => block.index), rect: range.getBoundingClientRect() } : null;
}
