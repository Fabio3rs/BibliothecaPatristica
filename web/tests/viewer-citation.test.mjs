import test from 'node:test';
import assert from 'node:assert/strict';

import {
  blockSide,
  canonicalPageUrl,
  citableAuthor,
  citableWork,
  formatQuote,
  formatReference,
  joinQuote,
  narrowToSides,
  parseVolumeId,
  printedPage,
} from '../public/scripts/viewer-citation.mjs';

const strings = {
  pdfPage: 'p. {page} do PDF',
  source: 'Bibliotheca Patristica Digital',
  availableAt: 'Disponível em',
  accessedOn: 'Acesso em',
};
const map = { unit: 'column', first_page: 299, numbers: [307, 309, 309, 0], inferred: [301] };
const url = 'https://site.test/viewer?doc=PG059&page=300';
const base = { volumeId: 'PG059', pdfPage: 300, url, accessDate: '26 de dezembro de 2026', strings };

test('parses volume ids, including split volumes', () => {
  assert.equal(parseVolumeId('PG059').label, 'PG 59');
  assert.equal(parseVolumeId('PG007.01').label, 'PG 7/1');
  assert.equal(parseVolumeId('PL115-1').label, 'PL 115/1');
});

test('looks up the printed columns and reports inferred or missing ones', () => {
  assert.deepEqual(printedPage(map, 300), { unit: 'column', first: 309, last: 310, inferred: false });
  assert.equal(printedPage(map, 301).inferred, true);
  assert.equal(printedPage(map, 302), null);
  assert.equal(printedPage(map, 999), null);
  assert.equal(printedPage(null, 300), null);
});

test('narrows the reference to the column of the selected block', () => {
  assert.equal(blockSide([103, 80, 500, 935]), 'left');
  assert.equal(blockSide([505, 80, 930, 935]), 'right');
  assert.equal(blockSide([100, 55, 925, 75]), 'both');
  assert.equal(blockSide(null), 'both');
  const printed = printedPage(map, 300);
  const short = (sides) => formatReference('short', { ...base, printed: narrowToSides(printed, sides) });
  assert.equal(short(['left']), 'PG 59, 309');
  assert.equal(short(['right', 'right']), 'PG 59, 310');
  assert.equal(short(['left', 'right']), 'PG 59, 309–310');
});

test('never presents a PDF page as a printed one', () => {
  assert.equal(formatReference('short', { ...base, printed: null }), 'PG 59, p. 300 do PDF');
  const page = { unit: 'page', first: 10, last: 10 };
  assert.equal(formatReference('short', { ...base, volumeId: 'PO002', printed: page }), 'PO 2, p. 10');
});

test('discards placeholder authors and works that only describe the volume', () => {
  for (const value of ['não identificado na página', 'Desconhecido', 'Anônimo', 'Vários', 'S', '', null]) {
    assert.equal(citableAuthor(value), '', String(value));
  }
  assert.equal(citableAuthor('João Crisóstomo'), 'João Crisóstomo');
  assert.equal(citableAuthor('Notkerus Balbulus'), 'Notkerus Balbulus');
  assert.equal(citableWork('PL111 — Patrologia Latina, Tomus CXI'), '');
  assert.equal(citableWork('Patrologiae Cursus Completus — Patrologia Latina, PL 104'), '');
  assert.equal(citableWork('PG 75 — Thesaurus de sancta Trinitate'), 'Thesaurus de sancta Trinitate');
});

test('formats full references without inventing an author', () => {
  const printed = narrowToSides(printedPage(map, 300), ['left']);
  const data = { ...base, printed, author: 'João Crisóstomo', work: 'Homiliae in Joannem' };
  assert.equal(
    formatReference('abnt', data),
    `JOÃO CRISÓSTOMO. Homiliae in Joannem. In: MIGNE, J.-P. (ed.). Patrologia Graeca. v. 59, col. 309. Disponível em: ${url}. Acesso em: 26 de dezembro de 2026.`,
  );
  assert.equal(
    formatReference('apa', data),
    `João Crisóstomo. (n.d.). Homiliae in Joannem. In J.-P. Migne (Ed.), Patrologia Graeca (Vol. 59, col. 309). Bibliotheca Patristica Digital. ${url}`,
  );
  assert.match(formatReference('chicago', data), /“Homiliae in Joannem\.” In Patrologia Graeca, ed\. J\.-P\. Migne, vol\. 59, col\. 309\./);
  const anonymous = formatReference('abnt', { ...data, author: 'não identificado na página', work: '' });
  assert.ok(anonymous.startsWith('MIGNE, J.-P. (ed.). Patrologia Graeca.'), anonymous);
});

test('builds a canonical URL without session parameters', () => {
  assert.equal(
    canonicalPageUrl('https://site.test/en/viewer?doc=PG059&page=300&highlight=lux&mb=x&view=reading#a', 'PG059', 300),
    'https://site.test/en/viewer?doc=PG059&page=300',
  );
});

test('joins text across blocks, drops note calls and keeps edition page marks', () => {
  assert.equal(joinQuote(['Πολλάκις ἐνι-', 'ψάμην ἐκεῖ']), 'Πολλάκις ἐνιψάμην ἐκεῖ');
  assert.equal(joinQuote(['ἐκ τῆς ἀνδρείας [sup]a[/sup], ἐκ τῆς [330] πίστεως']), 'ἐκ τῆς ἀνδρείας, ἐκ τῆς [330] πίστεως');
  assert.equal(formatQuote('lux', 'PG 59, 309', 'short'), '«lux» (PG 59, 309)');
});
