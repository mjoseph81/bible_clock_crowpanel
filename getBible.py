import re
import struct
import os

CACHE_FILE = "pg1581.txt"

with open(CACHE_FILE, "r", encoding="utf-8") as f:
    raw_text = f.read().replace("’", "'")

BOOK_ALIASES = {
    "THE BOOK OF GENESIS": "Genesis",
    "THE BOOK OF EXODUS": "Exodus",
    "THE BOOK OF LEVITICUS": "Leviticus",
    "THE BOOK OF NUMBERS": "Numbers",
    "THE BOOK OF DEUTERONOMY": "Deuteronomy",
    "THE BOOK OF JOSUE": "Joshua",
    "THE BOOK OF JUDGES": "Judges",
    "THE BOOK OF RUTH": "Ruth",
    "THE FIRST BOOK OF SAMUEL": "1 Samuel",
    "THE FIRST BOOK OF SAMUEL, OTHERWISE CALLED THE FIRST BOOK OF KINGS": "1 Samuel",
    "THE SECOND BOOK OF SAMUEL": "2 Samuel",
    "THE SECOND BOOK OF SAMUEL, OTHERWISE CALLED THE SECOND BOOK OF KINGS": "2 Samuel",
    "THE THIRD BOOK OF KINGS": "1 Kings",
    "THE FOURTH BOOK OF KINGS": "2 Kings",
    "THE FIRST BOOK OF PARALIPOMENON": "1 Chronicles",
    "THE SECOND BOOK OF PARALIPOMENON": "2 Chronicles",
    "THE FIRST BOOK OF ESDRAS": "Ezra",
    "THE BOOK OF NEHEMIAS": "Nehemiah",
    "THE SECOND BOOK OF ESDRAS": "Nehemiah",
    "THE SECOND BOOK OF ESDRAS, OTHERWISE CALLED THE BOOK OF NEHEMIAS": "Nehemiah",
    "THE BOOK OF TOBIAS": "Tobit",
    "THE BOOK OF JUDITH": "Judith",
    "THE BOOK OF ESTHER": "Esther",
    "THE BOOK OF JOB": "Job",
    "THE BOOK OF PSALMS": "Psalms",
    "THE BOOK OF PROVERBS": "Proverbs",
    "ECCLESIASTES": "Ecclesiastes",
    "THE BOOK OF ECCLESIASTES": "Ecclesiastes",
    "SOLOMON'S CANTICLE OF CANTICLES": "Song of Solomon",
    "THE CANTICLE OF CANTICLES": "Song of Solomon",
    "THE BOOK OF WISDOM": "Wisdom",
    "ECCLESIASTICUS": "Sirach",
    "THE BOOK OF ECCLESIASTICUS": "Sirach",
    "THE PROPHECY OF ISAIAS": "Isaiah",
    "THE PROPHECY OF JEREMIAS": "Jeremiah",
    "THE LAMENTATIONS OF JEREMIAS": "Lamentations",
    "THE PROPHECY OF BARUCH": "Baruch",
    "THE PROPHECY OF EZECHIEL": "Ezekiel",
    "THE PROPHECY OF DANIEL": "Daniel",
    "THE PROPHECY OF OSEE": "Hosea",
    "THE PROPHECY OF JOEL": "Joel",
    "THE PROPHECY OF AMOS": "Amos",
    "THE PROPHECY OF ABDIAS": "Obadiah",
    "THE PROPHECY OF JONAS": "Jonah",
    "THE PROPHECY OF MICHEAS": "Micah",
    "THE PROPHECY OF NAHUM": "Nahum",
    "THE PROPHECY OF HABACUC": "Habakkuk",
    "THE PROPHECY OF SOPHONIAS": "Zephaniah",
    "THE PROPHECY OF AGGEUS": "Haggai",
    "THE PROPHECY OF ZACHARIAS": "Zechariah",
    "THE PROPHECY OF MALACHIAS": "Malachi",
    "THE FIRST BOOK OF MACHABEES": "1 Maccabees",
    "THE SECOND BOOK OF MACHABEES": "2 Maccabees",
    "THE HOLY GOSPEL OF JESUS CHRIST ACCORDING TO SAINT MATTHEW": "Matthew",
    "THE HOLY GOSPEL OF JESUS CHRIST ACCORDING TO ST. MATTHEW": "Matthew",
    "THE HOLY GOSPEL OF JESUS CHRIST ACCORDING TO MARK": "Mark",
    "THE HOLY GOSPEL OF JESUS CHRIST ACCORDING TO ST. MARK": "Mark",
    "THE HOLY GOSPEL OF JESUS CHRIST ACCORDING TO LUKE": "Luke",
    "THE HOLY GOSPEL OF JESUS CHRIST ACCORDING TO ST. LUKE": "Luke",
    "THE HOLY GOSPEL OF JESUS CHRIST ACCORDING TO ST. JOHN": "John",
    "THE ACTS OF THE APOSTLES": "Acts",
    "THE EPISTLE OF ST. PAUL THE APOSTLE TO THE ROMANS": "Romans",
    "THE FIRST EPISTLE OF ST. PAUL TO THE CORINTHIANS": "1 Corinthians",
    "THE SECOND EPISTLE OF ST. PAUL TO THE CORINTHIANS": "2 Corinthians",
    "THE EPISTLE OF ST. PAUL TO THE GALATIANS": "Galatians",
    "THE EPISTLE OF ST. PAUL TO THE EPHESIANS": "Ephesians",
    "THE EPISTLE OF ST. PAUL TO THE PHILIPPIANS": "Philippians",
    "THE EPISTLE OF ST. PAUL TO THE COLOSSIANS": "Colossians",
    "THE FIRST EPISTLE OF ST. PAUL TO THE THESSALONIANS": "1 Thessalonians",
    "THE SECOND EPISTLE OF ST. PAUL TO THE THESSALONIANS": "2 Thessalonians",
    "THE FIRST EPISTLE OF ST. PAUL TO TIMOTHY": "1 Timothy",
    "THE SECOND EPISTLE OF ST. PAUL TO TIMOTHY": "2 Timothy",
    "THE EPISTLE OF ST. PAUL TO TITUS": "Titus",
    "THE EPISTLE OF ST. PAUL TO PHILEMON": "Philemon",
    "THE EPISTLE OF ST. PAUL TO THE HEBREWS": "Hebrews",
    "THE CATHOLIC EPISTLE OF ST. JAMES THE APOSTLE": "James",
    "THE FIRST EPISTLE OF ST. PETER THE APOSTLE": "1 Peter",
    "THE SECOND EPISTLE OF ST. PETER THE APOSTLE": "2 Peter",
    "THE FIRST EPISTLE OF ST. JOHN THE APOSTLE": "1 John",
    "THE SECOND EPISTLE OF ST. JOHN THE APOSTLE": "2 John",
    "THE THIRD EPISTLE OF ST. JOHN THE APOSTLE": "3 John",
    "THE CATHOLIC EPISTLE OF ST. JUDE THE APOSTLE": "Jude",
    "THE CATHOLIC EPISTLE OF ST. JUDE": "Jude",
    "THE APOCALYPSE OF ST. JOHN THE APOSTLE": "Revelation",
}

buckets = {(h, m): [] for h in range(1, 13) for m in range(60)}
verse_count = 0
books_seen = set()

# Matches "1:1. In the beginning..." (with optional period after verse number)
verse_colon_re = re.compile(r"^(\d+):(\d+)\.?\s+(.+)$")

current_book = None
cur_chap = None
cur_verse = None
cur_lines = []

def flush_verse():
    global verse_count
    if current_book and cur_chap is not None and cur_verse is not None and cur_lines:
        text = " ".join(" ".join(cur_lines).split())
        if 1 <= cur_chap <= 12 and text:
            if 1 <= cur_verse <= 59:
                buckets[(cur_chap, cur_verse)].append(f"{current_book} {cur_chap}:{cur_verse}|{text}")
                verse_count += 1
            elif cur_verse == 60:
                buckets[(cur_chap, 0)].append(f"{current_book} {cur_chap}:60|{text}")
                verse_count += 1

lines = raw_text.splitlines()

# Skip the Table of Contents at the top of pg1581.txt
start_idx = 0
for i, l in enumerate(lines):
    if "THE OLD TESTAMENT" in l.upper() and i > 100:
        start_idx = i
        break

for raw_line in lines[start_idx:]:
    line = raw_line.strip()
    if not line:
        flush_verse()
        cur_chap = None
        cur_verse = None
        cur_lines = []
        continue

    upper_line = line.upper()

    # 1. Book heading?
    matched_book = BOOK_ALIASES.get(upper_line)
    if not matched_book and upper_line.isupper() and "NEHEMIAS" in upper_line and len(upper_line) < 80:
        matched_book = "Nehemiah"

    if matched_book:
        flush_verse()
        cur_chap = None
        cur_verse = None
        cur_lines = []
        current_book = matched_book
        books_seen.add(current_book)
        continue

    if not current_book:
        continue

    # 2. Verse line ("1:1. Text...")
    vm_col = verse_colon_re.match(line)
    if vm_col:
        flush_verse()
        cur_chap = int(vm_col.group(1))
        cur_verse = int(vm_col.group(2))
        cur_lines = [vm_col.group(3)]
    elif cur_verse is not None:
        # Continuation lines of the same verse paragraph
        if not line.startswith("[") and not (line.isupper() and len(line) > 3):
            cur_lines.append(line)

flush_verse()

# Fallback for :00 minutes where no chapter has a verse 60
for h in range(1, 13):
    if not buckets[(h, 0)]:
        buckets[(h, 0)] = list(buckets[(h, 1)])

os.makedirs("data", exist_ok=True)

with open("data/verses.txt", "w", encoding="utf-8") as vf, open("data/index.bin", "wb") as idxf:
    for h in range(1, 13):
        for m in range(60):
            offset = vf.tell()
            entries = buckets[(h, m)]
            count = len(entries)
            for line in entries:
                vf.write(line + "\n")
            idxf.write(struct.pack("<IH", offset, count))

print(f"Done! Parsed {len(books_seen)}/73 books and indexed {verse_count} verses into data/verses.txt ({os.path.getsize('data/verses.txt') / 1024:.1f} KB) and data/index.bin.")