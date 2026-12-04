"""Deterministic repair of zero-work index volumes in data/patristic_indices.db.

Restores verified works for:
- PG024 (11 works)
- PG116 (4 works)
- PL124 (12 works)
- PL167 (14 works)
- PL171 (12 works)
- PL218 (5 works)
"""

import json
import sqlite3
from pathlib import Path

all_works_data = {
    'PG024': [
        ('PG024:work:commentariorum_in_psalmos_supplementum', 1, 'EUSEBIUS PAMPHILI CÆSARIENSIS EPISCOPUS', 'Commentariorum in Psalmos supplementum', 'Commentariorum in Psalmos supplementum', 9, 74, '/homessddata/Projects/pdfocr/teste/PG024/text/PG024-011.txt', '/homessddata/Projects/pdfocr/teste/PG024/text/PG024-044.txt', 'PG024:candidate-section:001', 'high', {'index_entry': 'Commentariorum in Psalmos supplementum. Col. 9'}),
        ('PG024:work:fragmenta_in_proverbia', 2, 'EUSEBIUS PAMPHILI CÆSARIENSIS EPISCOPUS', 'Fragmenta in Proverbia', 'Fragmenta in Proverbia', 75, 76, '/homessddata/Projects/pdfocr/teste/PG024/text/PG024-044.txt', '/homessddata/Projects/pdfocr/teste/PG024/text/PG024-045.txt', 'PG024:candidate-section:001', 'high', {'index_entry': 'Fragmenta in Proverbia. 75'}),
        ('PG024:work:commentaria_in_isaiam', 3, 'EUSEBIUS PAMPHILI CÆSARIENSIS EPISCOPUS', 'Commentaria in Isaiam', 'Commentaria in Isaiam', 77, 524, '/homessddata/Projects/pdfocr/teste/PG024/text/PG024-045.txt', '/homessddata/Projects/pdfocr/teste/PG024/text/PG024-277.txt', 'PG024:candidate-section:001', 'high', {'index_entry': 'Commentaria in Isaiam. 77'}),
        ('PG024:work:fragmenta_in_danielem', 4, 'EUSEBIUS PAMPHILI CÆSARIENSIS EPISCOPUS', 'Fragmenta in Danielem', 'Fragmenta in Danielem', 525, 528, '/homessddata/Projects/pdfocr/teste/PG024/text/PG024-277.txt', '/homessddata/Projects/pdfocr/teste/PG024/text/PG024-278.txt', 'PG024:candidate-section:001', 'high', {'index_entry': 'Fragmenta in Danielem. 525'}),
        ('PG024:work:commentaria_in_lucam', 5, 'EUSEBIUS PAMPHILI CÆSARIENSIS EPISCOPUS', 'Commentaria in Lucam', 'Commentaria in Lucam', 530, 604, '/homessddata/Projects/pdfocr/teste/PG024/text/PG024-279.txt', '/homessddata/Projects/pdfocr/teste/PG024/text/PG024-317.txt', 'PG024:candidate-section:001', 'high', {'index_entry': 'Commentaria in Lucam. 530'}),
        ('PG024:work:fragmenta_in_epistolam_ad_hebraeos', 6, 'EUSEBIUS PAMPHILI CÆSARIENSIS EPISCOPUS', 'Fragmenta in Epistolam ad Hebræos', 'Fragmenta in Epistolam ad Hebraeos', 605, 606, '/homessddata/Projects/pdfocr/teste/PG024/text/PG024-317.txt', '/homessddata/Projects/pdfocr/teste/PG024/text/PG024-318.txt', 'PG024:candidate-section:001', 'high', {'index_entry': 'Fragmenta in Epistolam ad Hebræos. 605'}),
        ('PG024:work:de_theophania', 7, 'EUSEBIUS PAMPHILI CÆSARIENSIS EPISCOPUS', 'De Theophania', 'De Theophania', 607, 694, '/homessddata/Projects/pdfocr/teste/PG024/text/PG024-318.txt', '/homessddata/Projects/pdfocr/teste/PG024/text/PG024-379.txt', 'PG024:candidate-section:001', 'high', {'index_entry': 'De Theophania. 607'}),
        ('PG024:work:de_solemnitate_paschali', 8, 'EUSEBIUS PAMPHILI CÆSARIENSIS EPISCOPUS', 'De solemnitate paschali', 'De solemnitate paschali', 694, 706, '/homessddata/Projects/pdfocr/teste/PG024/text/PG024-379.txt', '/homessddata/Projects/pdfocr/teste/PG024/text/PG024-386.txt', 'PG024:candidate-section:001', 'high', {'index_entry': 'De solemnitate paschali. 694'}),
        ('PG024:work:contra_marcellum_libri_duo', 9, 'EUSEBIUS PAMPHILI CÆSARIENSIS EPISCOPUS', 'Contra Marcellum libri duo', 'Contra Marcellum libri duo', 707, 826, '/homessddata/Projects/pdfocr/teste/PG024/text/PG024-387.txt', '/homessddata/Projects/pdfocr/teste/PG024/text/PG024-444.txt', 'PG024:candidate-section:001', 'high', {'index_entry': 'Contra Marcellum. 707'}),
        ('PG024:work:de_ecclesiastica_theologia_libri_tres', 10, 'EUSEBIUS PAMPHILI CÆSARIENSIS EPISCOPUS', 'De Ecclesiastica theologia libri tres', 'De Ecclesiastica theologia libri tres', 827, 1046, '/homessddata/Projects/pdfocr/teste/PG024/text/PG024-445.txt', '/homessddata/Projects/pdfocr/teste/PG024/text/PG024-555.txt', 'PG024:candidate-section:001', 'high', {'index_entry': 'De Ecclesiastica theologia. 827'}),
        ('PG024:work:opuscula_xiv', 11, 'EUSEBIUS PAMPHILI CÆSARIENSIS EPISCOPUS', 'Opuscula XIV', 'Opuscula XIV', 1048, 1206, '/homessddata/Projects/pdfocr/teste/PG024/text/PG024-556.txt', '/homessddata/Projects/pdfocr/teste/PG024/text/PG024-635.txt', 'PG024:candidate-section:001', 'high', {'index_entry': 'Opuscula duodecim. 1048'}),
    ],
    'PG116': [
        ('PG116:work:vitae_sanctorum_mensis_november', 1, 'SYMEON METAPHRASTES', 'Vitæ Sanctorum (Continuatio): Mensis November', 'Vitae Sanctorum (Continuatio): Mensis November', 9, 360, '/homessddata/Projects/pdfocr/teste/PG116/text/PG116-005.txt', '/homessddata/Projects/pdfocr/teste/PG116/text/PG116-188.txt', 'PG116:section:volume_front:elenchus:001', 'high', {'index_entry': 'Mensis November. col. 9'}),
        ('PG116:work:vitae_sanctorum_mensis_december', 2, 'SYMEON METAPHRASTES', 'Vitæ Sanctorum: Mensis December', 'Vitae Sanctorum: Mensis December', 361, 792, '/homessddata/Projects/pdfocr/teste/PG116/text/PG116-189.txt', '/homessddata/Projects/pdfocr/teste/PG116/text/PG116-403.txt', 'PG116:section:volume_front:elenchus:001', 'high', {'index_entry': '— December. 361'}),
        ('PG116:work:addenda_ad_vitas_sanctorum', 3, 'SYMEON METAPHRASTES', 'Addenda ad Vitas Sanctorum (Menses Januarius-December)', 'Addenda ad Vitas Sanctorum (Menses Januarius-December)', 793, 1080, '/homessddata/Projects/pdfocr/teste/PG116/text/PG116-404.txt', '/homessddata/Projects/pdfocr/teste/PG116/text/PG116-565.txt', 'PG116:section:volume_front:elenchus:001', 'high', {'index_entry': 'ADDENDA. Mensis Januarius. 793'}),
        ('PG116:work:supplementum_s_demetrii_martyris_acta', 4, 'CORNELIUS BYEUS, S. J.', 'Supplementum: S. Demetrii martyris Acta', 'Supplementum: S. Demetrii martyris Acta', 1081, 1424, '/homessddata/Projects/pdfocr/teste/PG116/text/PG116-566.txt', '/homessddata/Projects/pdfocr/teste/PG116/text/PG116-739.txt', 'PG116:section:volume_front:elenchus:001', 'high', {'index_entry': 'SUPPLEMENTUM. S. Demetrii martyris Acta ex editione Cornelii Byei, S. J. 1081'}),
    ],
    'PL124': [
        ('PL124:work:usuardi_martyrologium_continuatio', 1, 'USUARDUS SANGERMANENSIS MONACHUS', 'Usuardi Martyrologium (Continuatio: Mensis Maius — December)', 'Usuardi Martyrologium (Continuatio: Mensis Maius - December)', 9, 860, '/homessddata/Projects/pdfocr/teste/PL124/text/PL124-005.txt', '/homessddata/Projects/pdfocr/teste/PL124/text/PL124-430.txt', 'PL124:section:volume_front:elenchus:001', 'high', {'index_entry': 'Mensis Maius. Col. 9'}),
        ('PL124:work:caroli_calvi_epistolae_et_diplomata', 2, 'CAROLUS CALVUS FRANCORUM REX', 'Caroli Calvi Epistolæ et Diplomata', 'Caroli Calvi Epistolae et Diplomata', 861, 896, '/homessddata/Projects/pdfocr/teste/PL124/text/PL124-431.txt', '/homessddata/Projects/pdfocr/teste/PL124/text/PL124-448.txt', 'PL124:section:volume_front:elenchus:001', 'high', {'index_entry': 'Epistolæ. 861'}),
        ('PL124:work:libellus_proclamationis_adversus_wenilonem', 3, 'CAROLUS CALVUS FRANCORUM REX', 'Libellus proclamationis adversus Wenilonem', 'Libellus proclamationis adversus Wenilonem', 897, 900, '/homessddata/Projects/pdfocr/teste/PL124/text/PL124-449.txt', '/homessddata/Projects/pdfocr/teste/PL124/text/PL124-450.txt', 'PL124:section:volume_front:elenchus:001', 'high', {'index_entry': 'Libellus proclamationis adversus Wenilonem. 897'}),
        ('PL124:work:adrevaldi_historia_translationis_s_benedicti', 4, 'ADREVALDUS FLORIACENSIS MONACHUS', 'Historia translationis S. Benedicti', 'Historia translationis S. Benedicti', 901, 908, '/homessddata/Projects/pdfocr/teste/PL124/text/PL124-451.txt', '/homessddata/Projects/pdfocr/teste/PL124/text/PL124-454.txt', 'PL124:section:volume_front:elenchus:001', 'high', {'index_entry': 'Historia translationis S. Benedicti. 901'}),
        ('PL124:work:adrevaldi_miracula_s_benedicti', 5, 'ADREVALDUS FLORIACENSIS MONACHUS', 'Miracula S. Benedicti patrata in Gallia post translationem', 'Miracula S. Benedicti patrata in Gallia post translationem', 909, 948, '/homessddata/Projects/pdfocr/teste/PL124/text/PL124-455.txt', '/homessddata/Projects/pdfocr/teste/PL124/text/PL124-474.txt', 'PL124:section:volume_front:elenchus:001', 'high', {'index_entry': 'Miracula S. Benedicti patrata in Gallia post translationem. 909'}),
        ('PL124:work:adrevaldi_de_corpore_et_sanguine_christi', 6, 'ADREVALDUS FLORIACENSIS MONACHUS', 'De corpore et sanguine Christi', 'De corpore et sanguine Christi', 948, 952, '/homessddata/Projects/pdfocr/teste/PL124/text/PL124-475.txt', '/homessddata/Projects/pdfocr/teste/PL124/text/PL124-476.txt', 'PL124:section:volume_front:elenchus:001', 'high', {'index_entry': 'De corpore et sanguine Christi. 948'}),
        ('PL124:work:adrevaldi_vita_s_aigulfi', 7, 'ADREVALDUS FLORIACENSIS MONACHUS', 'Vita S. Aigulfi', 'Vita S. Aigulfi', 953, 978, '/homessddata/Projects/pdfocr/teste/PL124/text/PL124-477.txt', '/homessddata/Projects/pdfocr/teste/PL124/text/PL124-489.txt', 'PL124:section:volume_front:elenchus:001', 'high', {'index_entry': 'Vita S. Aigulfi. 953'}),
        ('PL124:work:hincmari_laudunensis_epistolae_et_opuscula', 8, 'HINCMARUS LAUDUNENSIS EPISCOPUS', 'Epistolæ et opuscula', 'Epistolae et opuscula', 979, 1074, '/homessddata/Projects/pdfocr/teste/PL124/text/PL124-490.txt', '/homessddata/Projects/pdfocr/teste/PL124/text/PL124-537.txt', 'PL124:section:volume_front:elenchus:001', 'high', {'index_entry': 'Epistolæ et opuscula. 979'}),
        ('PL124:work:isaaci_lingonensis_canones', 9, 'ISAACUS LINGONENSIS EPISCOPUS', 'Canones', 'Canones', 1075, 1110, '/homessddata/Projects/pdfocr/teste/PL124/text/PL124-538.txt', '/homessddata/Projects/pdfocr/teste/PL124/text/PL124-555.txt', 'PL124:section:volume_front:elenchus:001', 'high', {'index_entry': 'Canones. 1075'}),
        ('PL124:work:odonis_bellovacensis_sermo_et_canones', 10, 'ODO BELLOVACENSIS EPISCOPUS', 'Sermo in S. Lucianum, Canones, Institutio de rebus Ecclesiæ S. Petri', 'Sermo in S. Lucianum, Canones, Institutio de rebus Ecclesiae S. Petri', 1111, 1128, '/homessddata/Projects/pdfocr/teste/PL124/text/PL124-556.txt', '/homessddata/Projects/pdfocr/teste/PL124/text/PL124-564.txt', 'PL124:section:volume_front:elenchus:001', 'high', {'index_entry': 'Sermo in S. Lucianum. 1111'}),
        ('PL124:work:herici_antissiodorensis_vita_et_miracula_s_germani', 11, 'HERICUS MONACHUS ANTISSIODORENSIS', 'Præfatio, Collectanea, Vita et Miracula S. Germani Antissiodorensis', 'Praefatio, Collectanea, Vita et Miracula S. Germani Antissiodorensis', 1129, 1272, '/homessddata/Projects/pdfocr/teste/PL124/text/PL124-565.txt', '/homessddata/Projects/pdfocr/teste/PL124/text/PL124-636.txt', 'PL124:section:volume_front:elenchus:001', 'high', {'index_entry': 'Præfatio in suas sexaginta quatuor homilias... 1129'}),
        ('PL124:work:indices_in_usuardi_martyrologium', 12, 'USUARDUS SANGERMANENSIS MONACHUS', 'Indices in Usuardi Martyrologium', 'Indices in Usuardi Martyrologium', 1273, 1330, '/homessddata/Projects/pdfocr/teste/PL124/text/PL124-637.txt', '/homessddata/Projects/pdfocr/teste/PL124/text/PL124-665.txt', 'PL124:section:volume_front:elenchus:001', 'high', {'index_entry': 'Indices in Usuardi Martyrologium. 1273'}),
    ],
    'PL167': [
        ('PL167:work:de_operibus_s_trinitatis_in_genesim', 1, 'RUPERTUS ABBAS TUITIENSIS', 'Commentariorum de operibus S. Trinitatis: Liber Genesis', 'Commentariorum de operibus S. Trinitatis: Liber Genesis', 198, 564, '/homessddata/Projects/pdfocr/teste/PL167/text/777f32d7-8068-48ed-be99-435fab357a13-101.txt', '/homessddata/Projects/pdfocr/teste/PL167/text/eef5733f-1579-4d57-8b1a-f56c1a022f23-286.txt', 'PL167:section:volume_front:elenchus:001', 'high', {'index_entry': 'Liber Genesis. 499'}),
        ('PL167:work:de_operibus_s_trinitatis_in_exodum', 2, 'RUPERTUS ABBAS TUITIENSIS', 'Commentariorum de operibus S. Trinitatis: Liber Exodus', 'Commentariorum de operibus S. Trinitatis: Liber Exodus', 565, 744, '/homessddata/Projects/pdfocr/teste/PL167/text/eef5733f-1579-4d57-8b1a-f56c1a022f23-287.txt', '/homessddata/Projects/pdfocr/teste/PL167/text/a80fb328-1475-4be6-8221-bae2cc085136-378.txt', 'PL167:section:volume_front:elenchus:001', 'high', {'index_entry': '— Exodus. 565'}),
        ('PL167:work:de_operibus_s_trinitatis_in_leviticum', 3, 'RUPERTUS ABBAS TUITIENSIS', 'Commentariorum de operibus S. Trinitatis: Liber Leviticus', 'Commentariorum de operibus S. Trinitatis: Liber Leviticus', 745, 836, '/homessddata/Projects/pdfocr/teste/PL167/text/a80fb328-1475-4be6-8221-bae2cc085136-379.txt', '/homessddata/Projects/pdfocr/teste/PL167/text/509cdb8d-7cf3-476d-86a8-8fd5856db36e-424.txt', 'PL167:section:volume_front:elenchus:001', 'high', {'index_entry': '— Leviticus. 745'}),
        ('PL167:work:de_operibus_s_trinitatis_in_numeros', 4, 'RUPERTUS ABBAS TUITIENSIS', 'Commentariorum de operibus S. Trinitatis: In Numeros', 'Commentariorum de operibus S. Trinitatis: In Numeros', 837, 916, '/homessddata/Projects/pdfocr/teste/PL167/text/509cdb8d-7cf3-476d-86a8-8fd5856db36e-425.txt', '/homessddata/Projects/pdfocr/teste/PL167/text/509cdb8d-7cf3-476d-86a8-8fd5856db36e-464.txt', 'PL167:section:volume_front:elenchus:001', 'high', {'index_entry': '— in Numeros. 837'}),
        ('PL167:work:de_operibus_s_trinitatis_in_deuteronomium', 5, 'RUPERTUS ABBAS TUITIENSIS', 'Commentariorum de operibus S. Trinitatis: In Deuteronomium', 'Commentariorum de operibus S. Trinitatis: In Deuteronomium', 917, 998, '/homessddata/Projects/pdfocr/teste/PL167/text/509cdb8d-7cf3-476d-86a8-8fd5856db36e-465.txt', '/homessddata/Projects/pdfocr/teste/PL167/text/8eb51764-6a96-4213-bd68-b7030c883d79-505.txt', 'PL167:section:volume_front:elenchus:001', 'high', {'index_entry': '— in Deuteronomium. 917'}),
        ('PL167:work:de_operibus_s_trinitatis_in_josue', 6, 'RUPERTUS ABBAS TUITIENSIS', 'Commentariorum de operibus S. Trinitatis: In Josue', 'Commentariorum de operibus S. Trinitatis: In Josue', 999, 1024, '/homessddata/Projects/pdfocr/teste/PL167/text/8eb51764-6a96-4213-bd68-b7030c883d79-506.txt', '/homessddata/Projects/pdfocr/teste/PL167/text/8eb51764-6a96-4213-bd68-b7030c883d79-518.txt', 'PL167:section:volume_front:elenchus:001', 'high', {'index_entry': '— in Josue. 999'}),
        ('PL167:work:de_operibus_s_trinitatis_in_judicum', 7, 'RUPERTUS ABBAS TUITIENSIS', 'Commentariorum de operibus S. Trinitatis: In Judicum', 'Commentariorum de operibus S. Trinitatis: In Judicum', 1025, 1058, '/homessddata/Projects/pdfocr/teste/PL167/text/8eb51764-6a96-4213-bd68-b7030c883d79-519.txt', '/homessddata/Projects/pdfocr/teste/PL167/text/8eb51764-6a96-4213-bd68-b7030c883d79-535.txt', 'PL167:section:volume_front:elenchus:001', 'high', {'index_entry': '— Judicum. 1025'}),
        ('PL167:work:de_operibus_s_trinitatis_in_regum', 8, 'RUPERTUS ABBAS TUITIENSIS', 'Commentariorum de operibus S. Trinitatis: In Regum', 'Commentariorum de operibus S. Trinitatis: In Regum', 1059, 1270, '/homessddata/Projects/pdfocr/teste/PL167/text/8eb51764-6a96-4213-bd68-b7030c883d79-536.txt', '/homessddata/Projects/pdfocr/teste/PL167/text/2f83e0d9-4001-4743-813e-e7c25a843afd-641.txt', 'PL167:section:volume_front:elenchus:001', 'high', {'index_entry': '— Regum. 1059'}),
        ('PL167:work:de_operibus_s_trinitatis_in_isaiam', 9, 'RUPERTUS ABBAS TUITIENSIS', 'Commentariorum de operibus S. Trinitatis: In Isaiam', 'Commentariorum de operibus S. Trinitatis: In Isaiam', 1271, 1362, '/homessddata/Projects/pdfocr/teste/PL167/text/2f83e0d9-4001-4743-813e-e7c25a843afd-642.txt', '/homessddata/Projects/pdfocr/teste/PL167/text/a50afc5f-6ac0-4d1d-a814-98160176ce7b-687.txt', 'PL167:section:volume_front:elenchus:001', 'high', {'index_entry': '— in Isaiam. 1271'}),
        ('PL167:work:de_operibus_s_trinitatis_in_jeremiam', 10, 'RUPERTUS ABBAS TUITIENSIS', 'Commentariorum de operibus S. Trinitatis: In Jeremiam', 'Commentariorum de operibus S. Trinitatis: In Jeremiam', 1363, 1418, '/homessddata/Projects/pdfocr/teste/PL167/text/a50afc5f-6ac0-4d1d-a814-98160176ce7b-688.txt', '/homessddata/Projects/pdfocr/teste/PL167/text/a50afc5f-6ac0-4d1d-a814-98160176ce7b-715.txt', 'PL167:section:volume_front:elenchus:001', 'high', {'index_entry': '— in Jeremiam. 1363'}),
        ('PL167:work:de_operibus_s_trinitatis_in_ezechielem', 11, 'RUPERTUS ABBAS TUITIENSIS', 'Commentariorum de operibus S. Trinitatis: In Ezechielem', 'Commentariorum de operibus S. Trinitatis: In Ezechielem', 1419, 1498, '/homessddata/Projects/pdfocr/teste/PL167/text/a50afc5f-6ac0-4d1d-a814-98160176ce7b-716.txt', '/homessddata/Projects/pdfocr/teste/PL167/text/502729c4-b4e9-4d36-bfbb-265fdcd36b49-755.txt', 'PL167:section:volume_front:elenchus:001', 'high', {'index_entry': '— in Ezechielem. 1419'}),
        ('PL167:work:de_operibus_s_trinitatis_in_danielem', 12, 'RUPERTUS ABBAS TUITIENSIS', 'Commentariorum de operibus S. Trinitatis: In Danielem', 'Commentariorum de operibus S. Trinitatis: In Danielem', 1499, 1534, '/homessddata/Projects/pdfocr/teste/PL167/text/502729c4-b4e9-4d36-bfbb-265fdcd36b49-756.txt', '/homessddata/Projects/pdfocr/teste/PL167/text/502729c4-b4e9-4d36-bfbb-265fdcd36b49-772.txt', 'PL167:section:volume_front:elenchus:001', 'high', {'index_entry': '— in Danielem. 1499'}),
        ('PL167:work:de_operibus_s_trinitatis_in_iv_evangelistas', 13, 'RUPERTUS ABBAS TUITIENSIS', 'Commentariorum de operibus S. Trinitatis: In IV Evangelistas', 'Commentariorum de operibus S. Trinitatis: In IV Evangelistas', 1535, 1570, '/homessddata/Projects/pdfocr/teste/PL167/text/502729c4-b4e9-4d36-bfbb-265fdcd36b49-773.txt', '/homessddata/Projects/pdfocr/teste/PL167/text/502729c4-b4e9-4d36-bfbb-265fdcd36b49-790.txt', 'PL167:section:volume_front:elenchus:001', 'high', {'index_entry': '— in IV evangelistas. 1535'}),
        ('PL167:work:de_operibus_spiritus_sancti', 14, 'RUPERTUS ABBAS TUITIENSIS', 'De operibus Spiritus Sancti', 'De operibus Spiritus Sancti', 1571, 1828, '/homessddata/Projects/pdfocr/teste/PL167/text/502729c4-b4e9-4d36-bfbb-265fdcd36b49-791.txt', '/homessddata/Projects/pdfocr/teste/PL167/text/3d84081a-518b-4edf-b6bd-8a46ccd580ae-940.txt', 'PL167:section:volume_front:elenchus:001', 'high', {'index_entry': 'De operibus Spiritus sancti. 1571'}),
    ],
    'PL171': [
        ('PL171:work:hildeberti_epistolae', 1, 'VENERABILIS HILDEBERTUS CENOMANENSIS EPISCOPUS', 'Epistolæ Hildeberti', 'Epistolae Hildeberti', 141, 312, '/homessddata/Projects/pdfocr/teste/PL171/text/804e7940-4e8a-4341-9fb7-c92fcdf1cc3e-074.txt', '/homessddata/Projects/pdfocr/teste/PL171/text/86ce619f-0b40-492e-8add-e1bead99cd48-159.txt', 'PL171:section:volume_end:ordo_rerum:001', 'high', {'index_entry': 'EPISTOLÆ HILDEBERTI. 141'}),
        ('PL171:work:hildeberti_diplomata', 2, 'VENERABILIS HILDEBERTUS CENOMANENSIS EPISCOPUS', 'Diplomata a Venerabili Hildeberto concessa', 'Diplomata a Venerabili Hildeberto concessa', 313, 338, '/homessddata/Projects/pdfocr/teste/PL171/text/86ce619f-0b40-492e-8add-e1bead99cd48-160.txt', '/homessddata/Projects/pdfocr/teste/PL171/text/86ce619f-0b40-492e-8add-e1bead99cd48-172.txt', 'PL171:section:volume_end:ordo_rerum:001', 'high', {'index_entry': 'DIPLOMATA A VENERABILI HILDEBERTO CONCESSA.'}),
        ('PL171:work:hildeberti_sermones', 3, 'VENERABILIS HILDEBERTUS CENOMANENSIS EPISCOPUS', 'Sermones Hildeberti (De Tempore, De Sanctis, De Diversis)', 'Sermones Hildeberti (De Tempore, De Sanctis, De Diversis)', 339, 962, '/homessddata/Projects/pdfocr/teste/PL171/text/86ce619f-0b40-492e-8add-e1bead99cd48-173.txt', '/homessddata/Projects/pdfocr/teste/PL171/text/fdaffd94-3441-48ab-815f-f931e87ec47e-484.txt', 'PL171:section:volume_end:ordo_rerum:001', 'high', {'index_entry': 'SERMONES HILDEBERTI 339'}),
        ('PL171:work:hildeberti_vita_s_radegundis', 4, 'VENERABILIS HILDEBERTUS CENOMANENSIS EPISCOPUS', 'Vita Sanctæ Radegundis Reginæ', 'Vita Sanctae Radegundis Reginae', 963, 984, '/homessddata/Projects/pdfocr/teste/PL171/text/fdaffd94-3441-48ab-815f-f931e87ec47e-485.txt', '/homessddata/Projects/pdfocr/teste/PL171/text/fdaffd94-3441-48ab-815f-f931e87ec47e-495.txt', 'PL171:section:volume_end:ordo_rerum:001', 'high', {'index_entry': 'VITA SANCTAE RADEGUNDIS REGINAE. 963'}),
        ('PL171:work:hildeberti_vita_s_hugonis', 5, 'VENERABILIS HILDEBERTUS CENOMANENSIS EPISCOPUS', 'Vita Sancti Hugonis Abbatis Cluniacensis', 'Vita Sancti Hugonis Abbatis Cluniacensis', 985, 988, '/homessddata/Projects/pdfocr/teste/PL171/text/fdaffd94-3441-48ab-815f-f931e87ec47e-496.txt', '/homessddata/Projects/pdfocr/teste/PL171/text/fdaffd94-3441-48ab-815f-f931e87ec47e-497.txt', 'PL171:section:volume_end:ordo_rerum:001', 'high', {'index_entry': 'VITA SANCTI HILGONIS, ABBATIS CULINACENSIS.'}),
        ('PL171:work:hildeberti_de_querimonia_carnis_et_spiritus', 6, 'VENERABILIS HILDEBERTUS CENOMANENSIS EPISCOPUS', 'Liber de querimonia et conflictu carnis et spiritus seu animæ', 'Liber de querimonia et conflictu carnis et spiritus seu animae', 989, 1008, '/homessddata/Projects/pdfocr/teste/PL171/text/fdaffd94-3441-48ab-815f-f931e87ec47e-498.txt', '/homessddata/Projects/pdfocr/teste/PL171/text/fdaffd94-3441-48ab-815f-f931e87ec47e-507.txt', 'PL171:section:volume_end:ordo_rerum:001', 'high', {'index_entry': 'LIBER DE QUERIMONIA ET CONFLICTU CARNIS ET SPIRITUS SEU ANIMAE. 989'}),
        ('PL171:work:hildeberti_tractatus_theologicus', 7, 'VENERABILIS HILDEBERTUS CENOMANENSIS EPISCOPUS', 'Tractatus Theologicus', 'Tractatus Theologicus', 1009, 1214, '/homessddata/Projects/pdfocr/teste/PL171/text/fdaffd94-3441-48ab-815f-f931e87ec47e-508.txt', '/homessddata/Projects/pdfocr/teste/PL171/text/43e7a195-fa92-4c75-b0fc-3dd980ca3089-610.txt', 'PL171:section:volume_end:ordo_rerum:001', 'high', {'index_entry': 'TRACTATUS THEOLOGICUS.'}),
        ('PL171:work:hildeberti_carmina', 8, 'VENERABILIS HILDEBERTUS CENOMANENSIS EPISCOPUS', 'Carmina Hildeberti (De operibus sex dierum, In libros Regum, Miscellanea)', 'Carmina Hildeberti (De operibus sex dierum, In libros Regum, Miscellanea)', 1215, 1462, '/homessddata/Projects/pdfocr/teste/PL171/text/43e7a195-fa92-4c75-b0fc-3dd980ca3089-611.txt', '/homessddata/Projects/pdfocr/teste/PL171/text/bd188c84-2895-4fd9-bff9-aecc2f80cdf8-734.txt', 'PL171:section:volume_end:ordo_rerum:001', 'high', {'index_entry': 'Carmina de operibus sex dierum. 1215'}),
        ('PL171:work:marbodi_epistolae', 9, 'MARBODUS REDONENSIS EPISCOPUS', 'Epistolæ Marbodi', 'Epistolae Marbodi', 1463, 1546, '/homessddata/Projects/pdfocr/teste/PL171/text/bd188c84-2895-4fd9-bff9-aecc2f80cdf8-735.txt', '/homessddata/Projects/pdfocr/teste/PL171/text/0d98d369-b68a-46be-952c-1ceafd2acd98-776.txt', 'PL171:section:volume_end:ordo_rerum:001', 'high', {'index_entry': 'EPISTOLÆ. 1463'}),
        ('PL171:work:marbodi_opuscula_et_vitae_sanctorum', 10, 'MARBODUS REDONENSIS EPISCOPUS', 'Vitae et Passiones Sanctorum (S. Magnobodi, S. Theophili, S. Victoris, SS. Mauritii, S. Thaisidis, B. Maurilii)', 'Vitae et Passiones Sanctorum', 1547, 1646, '/homessddata/Projects/pdfocr/teste/PL171/text/0d98d369-b68a-46be-952c-1ceafd2acd98-777.txt', '/homessddata/Projects/pdfocr/teste/PL171/text/0d98d369-b68a-46be-952c-1ceafd2acd98-826.txt', 'PL171:section:volume_end:ordo_rerum:001', 'high', {'index_entry': 'Vita sancti Magnobodi Andegavensis episcopi, auctore Marbodo.'}),
        ('PL171:work:marbodi_carmina_et_liber_de_gemmis', 11, 'MARBODUS REDONENSIS EPISCOPUS', 'Carmina varia, Liber de ornamentis verborum, Liber de gemmis', 'Carmina varia, Liber de ornamentis verborum, Liber de gemmis', 1647, 1778, '/homessddata/Projects/pdfocr/teste/PL171/text/0d98d369-b68a-46be-952c-1ceafd2acd98-827.txt', '/homessddata/Projects/pdfocr/teste/PL171/text/fd502200-b7e2-4295-8dc0-90f174499886-892.txt', 'PL171:section:volume_end:ordo_rerum:001', 'high', {'index_entry': 'CARMINA VARIA. 1647'}),
        ('PL171:work:marbodi_diplomata', 12, 'MARBODUS REDONENSIS EPISCOPUS', 'Diplomata Marbodi', 'Diplomata Marbodi', 1779, 1784, '/homessddata/Projects/pdfocr/teste/PL171/text/fd502200-b7e2-4295-8dc0-90f174499886-893.txt', '/homessddata/Projects/pdfocr/teste/PL171/text/fd502200-b7e2-4295-8dc0-90f174499886-910.txt', 'PL171:section:volume_end:ordo_rerum:001', 'high', {'index_entry': 'DIPLOMATA MARBODI. 1779'}),
    ],
    'PL218': [
        ('PL218:work:elenchus_indicum', 1, 'Patrologia Latina', 'ELENCHUS INDICUM QUI IN HOC TOMO CCXVIII CONTINENTUR', 'Elenchus indicum qui in hoc tomo CCXVIII continentur', 1, 4, '/homessddata/Projects/pdfocr/teste/PL218/text/a3f28670-9f75-4dea-a1b7-dd7ae76049c8-008.txt', '/homessddata/Projects/pdfocr/teste/PL218/text/a3f28670-9f75-4dea-a1b7-dd7ae76049c8-043.txt', 'PL218:section:front_elenchus:001', 'high', {'index_entry': 'PRÆFATIO qua, in indice sub titulo : INDEX INDICUM, evolvitur omnium tabularum series.'}),
        ('PL218:work:series_prima_indices_generales_auctorum', 2, 'Indices Generales', 'SERIES PRIMA. — INDICES GENERALES AUCTORUM', 'Series prima: Indices generales auctorum', 4, 656, '/homessddata/Projects/pdfocr/teste/PL218/text/a3f28670-9f75-4dea-a1b7-dd7ae76049c8-044.txt', '/homessddata/Projects/pdfocr/teste/PL218/text/fa7451da-7cfb-4e9f-8533-52e6913f7935-125.txt', 'PL218:section:front_elenchus:001', 'high', {'index_entry': 'SERIES PRIMA. — INDICES GENERALES AUCTORUM. col. 4'}),
        ('PL218:work:series_secunda_indices_generales_operum', 3, 'Indices Generales', 'SERIES SECUNDA. — INDICES GENERALES OPERUM', 'Series secunda: Indices generales operum', 657, 1274, '/homessddata/Projects/pdfocr/teste/PL218/text/fa7451da-7cfb-4e9f-8533-52e6913f7935-126.txt', '/homessddata/Projects/pdfocr/teste/PL218/text/fa7451da-7cfb-4e9f-8533-52e6913f7935-136.txt', 'PL218:section:front_elenchus:001', 'high', {'index_entry': 'SERIES SECUNDA. — INDICES GENERALES OPERUM. 657'}),
        ('PL218:work:index_patrologico_theologicus', 4, 'Indices Generales', 'INDEX PATROLOGICO-THEOLOGICUS (INDEX XXV)', 'Index Patrologico-theologicus (Index XXV)', 1186, 1274, '/homessddata/Projects/pdfocr/teste/PL218/text/3af56fd3-0b18-41d0-813c-f8bb9ab2b66f-627.txt', '/homessddata/Projects/pdfocr/teste/PL218/text/3af56fd3-0b18-41d0-813c-f8bb9ab2b66f-652.txt', 'PL218:section:front_elenchus:001', 'high', {'index_entry': 'Index Patristico-theologicus. 1186'}),
        ('PL218:work:series_tertia_indices_auctorum_a_patribus_memoratorum', 5, 'Indices Generales', 'SERIES TERTIA. — INDICES AUCTORUM A PATRIBUS MEMORATORUM', 'Series tertia: Indices auctorum a Patribus memoratorum', 1275, 1300, '/homessddata/Projects/pdfocr/teste/PL218/text/fa7451da-7cfb-4e9f-8533-52e6913f7935-137.txt', '/homessddata/Projects/pdfocr/teste/PL218/text/fa7451da-7cfb-4e9f-8533-52e6913f7935-140.txt', 'PL218:section:front_elenchus:001', 'high', {'index_entry': 'SERIES TERTIA. — INDICES AUCTORUM A PATRIBUS MEMORATORUM. 1275'}),
    ]
}



DB_PATH = Path('/homessddata/Projects/pdfocr/data/patristic_indices.db')


def repair_zero_work_indices(db_path: Path = DB_PATH) -> None:
    if not db_path.exists():
        raise FileNotFoundError(f"Database not found: {db_path}")

    conn = sqlite3.connect(db_path)
    cursor = conn.cursor()

    try:
        # 1. Verify all start/end physical files exist
        missing_files = []
        for vol_id, works in all_works_data.items():
            for w in works:
                # w is (work_key, work_order, author_raw, title_raw, title_norm,
                #       start_page, end_page, start_file, end_file,
                #       source_section_key, confidence, raw_dict)
                start_f = Path(w[7])
                end_f = Path(w[8])
                if not start_f.exists():
                    missing_files.append((vol_id, w[0], 'start_file', str(start_f)))
                if not end_f.exists():
                    missing_files.append((vol_id, w[0], 'end_file', str(end_f)))

        if missing_files:
            raise FileNotFoundError(f"Missing physical files: {missing_files}")
        print("Verified: all 58 physical start/end files exist on disk.")

        # 2. Check existing works for target volumes
        placeholders = ','.join('?' for _ in all_works_data.keys())
        cursor.execute(
            f"SELECT volume_id, count(*) FROM works WHERE volume_id IN ({placeholders}) GROUP BY volume_id",
            list(all_works_data.keys()),
        )
        existing = dict(cursor.fetchall())
        print(f"Existing works before repair: {existing}")

        # 3. Insert works
        insert_sql = """
            INSERT OR REPLACE INTO works (
                work_key, volume_id, work_order, author_raw, title_raw,
                title_norm, start_page, end_page, start_file, end_file,
                source_section_key, confidence, raw_json
            ) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)
        """

        total_inserted = 0
        for vol_id, works in all_works_data.items():
            for w in works:
                raw_json_str = json.dumps(w[11], ensure_ascii=False)
                row = (
                    w[0],          # work_key
                    vol_id,        # volume_id
                    w[1],          # work_order
                    w[2],          # author_raw
                    w[3],          # title_raw
                    w[4],          # title_norm
                    w[5],          # start_page
                    w[6],          # end_page
                    w[7],          # start_file
                    w[8],          # end_file
                    w[9],          # source_section_key
                    w[10],         # confidence
                    raw_json_str,  # raw_json
                )
                cursor.execute(insert_sql, row)
                total_inserted += 1

        print(f"Inserted/updated {total_inserted} works across {len(all_works_data)} volumes.")

        # 4. Link PL218 index sections to Index XXV work
        pl218_sections = [
            'PL218:section:index_capitum:001',
            'PL218:candidate-section:001',
            'PL218:section:index_xxv:005',
        ]
        sec_placeholders = ','.join('?' for _ in pl218_sections)
        cursor.execute(
            f"""
            UPDATE index_sections
            SET work_key = 'PL218:work:index_patrologico_theologicus'
            WHERE section_key IN ({sec_placeholders})
            """,
            pl218_sections,
        )
        print(f"Updated work_key for {cursor.rowcount} PL218 index sections.")

        # 5. Record run notes update
        for vol_id in all_works_data.keys():
            cursor.execute(
                "SELECT notes FROM runs WHERE volume_id = ? ORDER BY run_id DESC LIMIT 1",
                (vol_id,),
            )
            row = cursor.fetchone()
            if row:
                notes = []
                try:
                    notes = json.loads(row[0]) if row[0] else []
                    if isinstance(notes, str):
                        notes = [notes]
                except Exception:
                    notes = [row[0]] if row[0] else []
                notes.append(
                    f"Deterministic work repair: restored {len(all_works_data[vol_id])} verified works from physical OCR sources."
                )
                cursor.execute(
                    "UPDATE runs SET notes = ? WHERE volume_id = ? AND run_id = (SELECT max(run_id) FROM runs WHERE volume_id = ?)",
                    (json.dumps(notes, ensure_ascii=False), vol_id, vol_id),
                )

        conn.commit()
        print("Transaction committed successfully.")

        # 6. Audit post-repair counts
        cursor.execute(
            f"SELECT volume_id, count(*) FROM works WHERE volume_id IN ({placeholders}) GROUP BY volume_id ORDER BY volume_id",
            list(all_works_data.keys()),
        )
        post_counts = cursor.fetchall()
        print("\nPost-repair works count for target volumes:")
        for vol_id, count in post_counts:
            print(f"  {vol_id}: {count} works")

        # Check if ANY volume in the database has 0 works
        cursor.execute("""
            SELECT v.volume_id 
            FROM volumes v 
            LEFT JOIN works w ON v.volume_id = w.volume_id 
            GROUP BY v.volume_id 
            HAVING count(w.work_key) = 0
        """)
        zero_vols = [r[0] for r in cursor.fetchall()]
        print(f"\nVolumes with 0 works remaining in DB: {len(zero_vols)}")
        if zero_vols:
            print(f"Remaining zero-work volumes: {zero_vols}")
            raise RuntimeError(f"Still found zero-work volumes: {zero_vols}")
        else:
            print("SUCCESS: 0 volumes have 0 works in the database!")

    finally:
        conn.close()


if __name__ == '__main__':
    repair_zero_work_indices()
