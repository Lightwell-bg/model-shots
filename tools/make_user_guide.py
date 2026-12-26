"""Generate the Word user guides (docs/Model_Shots_User_Guide_{RU,EN}.docx).

Text lives in user_guide_ru.py and user_guide_en.py; screenshots come from docs/images
(English screenshots of the program from docs/images/en; the F3D viewer and the Russian
setup wizard are shared). Requires python-docx and Pillow. With --update-toc the table of
contents is filled in by the installed Microsoft Word (Windows only); without it the file
is still valid and holds a plain list of sections until the field is updated by hand (F9
in Word). --pdf also exports both guides to PDF with Word.
"""

import argparse
import io
import logging
import os
import re
import subprocess
import sys
from datetime import datetime, timezone
from pathlib import Path

from docx import Document
from docx.enum.style import WD_STYLE_TYPE
from docx.enum.text import WD_ALIGN_PARAGRAPH
from docx.opc.constants import RELATIONSHIP_TYPE
from docx.oxml import OxmlElement
from docx.oxml.ns import qn
from docx.shared import Cm, Pt, RGBColor
from PIL import Image, ImageDraw, ImageFont

sys.dont_write_bytecode = True  # keep tools/ free of __pycache__

import user_guide_en  # noqa: E402
import user_guide_ru  # noqa: E402

log = logging.getLogger("make_user_guide")

ROOT = Path(__file__).resolve().parent.parent
IMAGES_DIR = ROOT / "docs" / "images"
DOCS_DIR = ROOT / "docs"

FONT = "Segoe UI"
ACCENT = "2563EB"
HEADER_FILL = "EEF2FF"
NOTE_FILL = "F2F4F7"
TEXT_WIDTH_TWIPS = 9638  # A4 width minus two 2 cm margins

# key: (source file, crop box in pixels or None, width in the document in cm)
PICTURES = {
    "main": ("main.png", None, 17.0),
    "card1": ("main.png", (18, 56, 557, 354), 8.6),
    "card2": ("main.png", (18, 366, 557, 821), 7.2),
    "card4": ("main.png", (594, 570, 1356, 830), 12.0),
    "result": ("main.png", (594, 56, 1356, 560), 11.5),
    "menu": ("menu.png", (0, 0, 348, 280), 7.0),
    "views": ("views.png", None, 8.6),
    "language": ("menu_language.png", (0, 0, 516, 163), 10.0),
    "viewer": ("f3d_viewer.png", None, 13.0),
    "msi_welcome": ("msi-welcome.png", None, 9.5),
    "msi_folder": ("msi-folder.png", None, 9.5),
    "msi_finish": ("msi-finish.png", None, 9.5),
}

# The English window wraps some texts differently: card crops measured on docs/images/en/main.png.
PICTURES_EN = {
    "card1": ("main.png", (18, 56, 557, 367), 8.6),
    "card2": ("main.png", (18, 378, 557, 834), 7.2),
    "menu": ("menu.png", (0, 0, 316, 279), 6.4),
    "language": ("menu_language.png", (0, 0, 468, 163), 9.1),
}

# Letter markers drawn on the full screenshot (centres in source pixels). The positions fit
# both the Russian and the English window.
MARKERS = {
    "A": (362, 19), "B": (522, 91), "C": (522, 401), "D": (522, 866), "E": (1322, 91),
    "F": (1322, 605), "G": (712, 860), "H": (1150, 914), "I": (590, 590),
}

# Pictures that look the same in every interface language (taken from docs/images).
SHARED_PICTURES = {"viewer", "msi_welcome", "msi_folder", "msi_finish"}

INLINE = re.compile(r"(`[^`]+`|\[[^\]]+\]\([^)]+\))")
CYRILLIC = re.compile(r"([А-Яа-яЁё]+(?:[ -]+[А-Яа-яЁё]+)*)")


def _el(tag, **attrs):
    """Create a WordprocessingML element with w:-prefixed attributes."""
    element = OxmlElement(tag)
    for key, value in attrs.items():
        element.set(qn("w:" + key), str(value))
    return element


def _set_fonts(rpr, name=FONT):
    """Set all four font slots explicitly and drop theme references."""
    fonts = rpr.find(qn("w:rFonts"))
    if fonts is None:
        fonts = _el("w:rFonts")
        rpr.insert(0, fonts)
    fonts.attrib.clear()
    for slot in ("ascii", "hAnsi", "cs", "eastAsia"):
        fonts.set(qn("w:" + slot), name)


def _set_lang(rpr, lang):
    old = rpr.find(qn("w:lang"))
    if old is not None:
        rpr.remove(old)
    rpr.append(_el("w:lang", val=lang, eastAsia=lang, bidi="ar-SA"))


def _get_style(doc, name, kind=WD_STYLE_TYPE.PARAGRAPH, builtin=False):
    """Return the style, adding it if missing.

    Names that Word knows (toc 1, Hyperlink) must be added as built-in, otherwise
    Word replaces their formatting when it updates the table of contents.
    """
    try:
        return doc.styles[name]
    except KeyError:
        style = doc.styles.add_style(name, kind, builtin=builtin)
        if kind == WD_STYLE_TYPE.PARAGRAPH:
            style.base_style = doc.styles["Normal"]
        return style


def _style_font(style, size, color=None, bold=None):
    _set_fonts(style.element.get_or_add_rPr())
    style.font.size = Pt(size)
    if color:
        style.font.color.rgb = RGBColor.from_string(color)
    if bold is not None:
        style.font.bold = bold
    style.font.italic = False


def setup_styles(doc, lang):
    defaults = doc.styles.element.find(qn("w:docDefaults"))
    rpr = defaults.find(qn("w:rPrDefault")).find(qn("w:rPr"))
    _set_fonts(rpr)
    _set_lang(rpr, lang)

    normal = doc.styles["Normal"]
    _style_font(normal, 11)
    normal.paragraph_format.space_after = Pt(6)
    normal.paragraph_format.line_spacing = 1.1

    for name, size, color, before, after in (
            ("Title", 26, "101828", 0, 2), ("Subtitle", 15, ACCENT, 0, 2),
            ("Heading 1", 16, ACCENT, 16, 8), ("Heading 2", 12.5, ACCENT, 10, 4)):
        style = doc.styles[name]
        _style_font(style, size, color, bold=name != "Subtitle")
        fmt = style.paragraph_format
        fmt.space_before, fmt.space_after = Pt(before), Pt(after)
        fmt.keep_with_next = True
        ppr = style.element.get_or_add_pPr()
        border = ppr.find(qn("w:pBdr"))
        if border is not None:
            ppr.remove(border)
    title_rpr = doc.styles["Title"].element.get_or_add_rPr()
    for tag in ("w:spacing", "w:kern"):
        node = title_rpr.find(qn(tag))
        if node is not None:
            title_rpr.remove(node)

    note = _get_style(doc, "Note")
    _style_font(note, 10.5, "344054")
    note.paragraph_format.left_indent = Cm(0.2)
    note.paragraph_format.right_indent = Cm(0.2)
    note.paragraph_format.space_before = Pt(4)
    note.paragraph_format.space_after = Pt(8)
    note.element.get_or_add_pPr().append(_el("w:shd", val="clear", color="auto", fill=NOTE_FILL))

    caption = _get_style(doc, "Caption")
    _style_font(caption, 9.5, "667085", bold=False)
    caption.paragraph_format.alignment = WD_ALIGN_PARAGRAPH.CENTER
    caption.paragraph_format.space_after = Pt(10)

    cell = _get_style(doc, "Table Text")
    _style_font(cell, 10)
    cell.paragraph_format.space_after = Pt(0)
    cell.paragraph_format.line_spacing = 1.0

    toc = _get_style(doc, "toc 1", builtin=True)
    _style_font(toc, 11)
    toc.paragraph_format.space_after = Pt(1)
    tabs = toc.paragraph_format.tab_stops
    tabs.add_tab_stop(Cm(1.2))
    tabs.add_tab_stop(Cm(17.0), alignment=2, leader=1)  # right aligned, dot leader

    toc_title = _get_style(doc, "Contents Title")
    _style_font(toc_title, 13, "101828", bold=True)
    toc_title.paragraph_format.space_before = Pt(14)
    toc_title.paragraph_format.space_after = Pt(6)
    toc_title.paragraph_format.keep_with_next = True

    link = _get_style(doc, "Hyperlink", WD_STYLE_TYPE.CHARACTER, builtin=True)
    link.font.color.rgb = RGBColor.from_string(ACCENT)
    link.font.underline = True

    for name in ("Header", "Footer"):
        _style_font(doc.styles[name], 9, "667085")


class Numbering:
    """Real Word numbering: one abstract definition per kind, one w:num per list."""

    def __init__(self, doc):
        self.root = doc.part.numbering_part.element
        self.next_abstract = 100
        self.decimal = self._abstract("decimal", "%1.", 567, 397)
        self.bullet = self._abstract("bullet", "•", 567, 340)
        self.heading = self._abstract("decimal", "%1", 567, 567, style="Heading1")

    def _abstract(self, fmt, text, left, hanging, style=None):
        number = self.next_abstract
        self.next_abstract += 1
        abstract = _el("w:abstractNum", abstractNumId=number)
        abstract.append(_el("w:multiLevelType", val="singleLevel"))
        level = _el("w:lvl", ilvl=0)
        level.append(_el("w:start", val=1))
        level.append(_el("w:numFmt", val=fmt))
        if style:
            level.append(_el("w:pStyle", val=style))
        level.append(_el("w:lvlText", val=text))
        level.append(_el("w:lvlJc", val="left"))
        ppr = _el("w:pPr")
        ppr.append(_el("w:ind", left=left, hanging=hanging))
        level.append(ppr)
        abstract.append(level)
        # All abstractNum elements must precede the first num element.
        first_num = self.root.find(qn("w:num"))
        if first_num is None:
            self.root.append(abstract)
        else:
            first_num.addprevious(abstract)
        return number

    def new_list(self, abstract_id, restart=True):
        num = self.root.add_num(abstract_id)
        if restart:
            num.add_lvlOverride(ilvl=0).add_startOverride(1)
        return num.numId


def apply_numbering(paragraph, num_id):
    numpr = paragraph._p.get_or_add_pPr().get_or_add_numPr()
    numpr.get_or_add_ilvl().val = 0
    numpr.get_or_add_numId().val = num_id


class Writer:
    def __init__(self, content):
        version = read_version()
        self.blocks = with_version(content.BLOCKS, version)
        self.images = content.IMAGES
        self.meta = with_version(content.META, version)
        self.doc = Document()
        self.figure_no = 0
        setup_styles(self.doc, self.meta["lang"])
        self.numbering = Numbering(self.doc)
        heading_num = self.numbering.new_list(self.numbering.heading, restart=False)
        numpr = self.doc.styles["Heading 1"].element.get_or_add_pPr().get_or_add_numPr()
        numpr.get_or_add_numId().val = heading_num
        self._page_setup()

    # ---- inline text -------------------------------------------------------
    def _plain(self, paragraph, text):
        """Add text; Cyrillic fragments of the English guide are tagged as Russian."""
        if self.meta["lang"] == "ru-RU":
            paragraph.add_run(text)
            return
        for index, part in enumerate(CYRILLIC.split(text)):
            if part:
                run = paragraph.add_run(part)
                if index % 2:
                    _set_lang(run._r.get_or_add_rPr(), "ru-RU")

    def inline(self, paragraph, text):
        for part in INLINE.split(text):
            if not part:
                continue
            if part.startswith("`"):
                run = paragraph.add_run(part[1:-1])
                _set_fonts(run._r.get_or_add_rPr(), "Consolas")
                run.font.size = Pt(9.5 if paragraph.style.name == "Table Text" else 10)
            elif part.startswith("["):
                label, url = re.match(r"\[([^\]]+)\]\(([^)]+)\)", part).groups()
                self._hyperlink(paragraph, label, url)
            else:
                self._plain(paragraph, part)
        return paragraph

    def _hyperlink(self, paragraph, label, url):
        rel_id = paragraph.part.relate_to(url, RELATIONSHIP_TYPE.HYPERLINK, is_external=True)
        link = OxmlElement("w:hyperlink")
        link.set(qn("r:id"), rel_id)
        run = paragraph.add_run(label)
        run.style = self.doc.styles["Hyperlink"]
        link.append(run._r)
        paragraph._p.append(link)

    def paragraph(self, text, style=None):
        return self.inline(self.doc.add_paragraph(style=style), text)

    @staticmethod
    def _field(paragraph, instruction, result):
        """Insert a simple field with a cached result."""
        field = _el("w:fldSimple", instr=instruction)
        run = paragraph.add_run(result)
        field.append(run._r)
        paragraph._p.append(field)

    # ---- page furniture ----------------------------------------------------
    def _page_setup(self):
        section = self.doc.sections[0]
        section.page_width, section.page_height = Cm(21), Cm(29.7)
        for side in ("top_margin", "bottom_margin", "left_margin", "right_margin"):
            setattr(section, side, Cm(2))
        section.header_distance = section.footer_distance = Cm(1)
        header = section.header.paragraphs[0]
        header.text = "Model Shots"
        header.alignment = WD_ALIGN_PARAGRAPH.RIGHT
        footer = section.footer.paragraphs[0]
        footer.alignment = WD_ALIGN_PARAGRAPH.CENTER
        self._field(footer, "PAGE", "1")

    def title_block(self):
        self.doc.add_paragraph("Model Shots", style="Title")
        self.doc.add_paragraph(self.meta["subtitle"], style="Subtitle")
        self.doc.add_paragraph(self.meta["version_line"])

    def toc(self):
        """A real TOC field whose cached result is the plain list of sections."""
        self.doc.add_paragraph(self.meta["toc_heading"], style="Contents Title")
        titles = [block[1] for block in self.blocks if block[0] == "h1"]
        for index, title in enumerate(titles):
            paragraph = self.doc.add_paragraph(style="toc 1")
            if index == 0:
                self._fld_char(paragraph, "begin")
                instruction = _el("w:instrText")
                instruction.set(qn("xml:space"), "preserve")
                instruction.text = ' TOC \\o "1-1" \\h \\z \\u '
                paragraph.add_run()._r.append(instruction)
                self._fld_char(paragraph, "separate")
            paragraph.add_run(f"{index + 1}\t{title}")
            if index == len(titles) - 1:
                self._fld_char(paragraph, "end")

    @staticmethod
    def _fld_char(paragraph, kind):
        paragraph.add_run()._r.append(_el("w:fldChar", fldCharType=kind))

    # ---- blocks --------------------------------------------------------------
    def picture(self, key):
        language = self.meta["lang"]
        _, box, width_cm = picture_spec(key, language)
        with Image.open(picture_path(key, language)) as original:
            image = original.convert("RGB")
        if key == "main":
            draw_markers(image)
        if box:
            image = image.crop(box)
        buffer = io.BytesIO()
        image.save(buffer, format="PNG")
        buffer.seek(0)

        caption_text, alt_text = self.images[key]
        self.figure_no += 1
        paragraph = self.doc.add_paragraph()
        paragraph.alignment = WD_ALIGN_PARAGRAPH.CENTER
        paragraph.paragraph_format.keep_with_next = True
        paragraph.paragraph_format.space_after = Pt(2)
        paragraph.paragraph_format.line_spacing = 1.0
        shape = paragraph.add_run().add_picture(buffer, width=Cm(width_cm))
        shape._inline.docPr.set("descr", alt_text)
        shape._inline.docPr.set("title", caption_text)

        caption = self.doc.add_paragraph(style="Caption")
        caption.add_run(self.meta["figure"] + " ")
        self._field(caption, "SEQ Figure \\* ARABIC", str(self.figure_no))
        self._plain(caption, ". " + caption_text)

    def listing(self, items, abstract_id):
        num_id = self.numbering.new_list(abstract_id)
        for index, item in enumerate(items):
            if isinstance(item, tuple):
                self.picture(item[1])
                continue
            paragraph = self.paragraph(item)
            apply_numbering(paragraph, num_id)
            paragraph.paragraph_format.space_after = Pt(3)
            # A step introducing a picture stays on the same page with it.
            if index + 1 < len(items) and isinstance(items[index + 1], tuple):
                paragraph.paragraph_format.keep_with_next = True
            if index == len(items) - 1:
                paragraph.paragraph_format.space_after = Pt(8)

    def table(self, weights, rows):
        widths = [int(TEXT_WIDTH_TWIPS * w / sum(weights)) for w in weights]
        widths[-1] += TEXT_WIDTH_TWIPS - sum(widths)
        table = self.doc.add_table(rows=len(rows), cols=len(widths))
        table.style = self.doc.styles["Table Grid"]
        properties = table._tbl.tblPr
        width_node = properties.find(qn("w:tblW"))
        width_node.set(qn("w:type"), "dxa")
        width_node.set(qn("w:w"), str(TEXT_WIDTH_TWIPS))
        table.autofit = False  # fixed layout
        margins = _el("w:tblCellMar")
        for side, value in (("top", 40), ("left", 100), ("bottom", 40), ("right", 100)):
            margins.append(_el("w:" + side, w=value, type="dxa"))
        look = properties.find(qn("w:tblLook"))
        if look is None:
            properties.append(margins)
        else:
            look.addprevious(margins)
        for grid_col, width in zip(table._tbl.tblGrid.findall(qn("w:gridCol")), widths):
            grid_col.set(qn("w:w"), str(width))

        short = len(rows) <= 10
        for row_index, (row, values) in enumerate(zip(table.rows, rows)):
            trpr = row._tr.get_or_add_trPr()
            trpr.append(_el("w:cantSplit"))
            if row_index == 0:
                trpr.append(_el("w:tblHeader"))
            for cell, value, width in zip(row.cells, values, widths):
                tcpr = cell._tc.get_or_add_tcPr()
                tcw = tcpr.get_or_add_tcW()
                tcw.set(qn("w:type"), "dxa")
                tcw.set(qn("w:w"), str(width))
                if row_index == 0:
                    tcpr.append(_el("w:shd", val="clear", color="auto", fill=HEADER_FILL))
                paragraph = cell.paragraphs[0]
                paragraph.style = self.doc.styles["Table Text"]
                self.inline(paragraph, value)
                if row_index == 0:
                    for run in paragraph.runs:
                        run.bold = True
                # Keep the header with the first row, and short tables in one piece.
                if row_index < len(rows) - 1 and (short or row_index == 0):
                    paragraph.paragraph_format.keep_with_next = True
        spacer = self.doc.add_paragraph()
        spacer.paragraph_format.space_after = Pt(0)
        spacer.paragraph_format.line_spacing = 0.8

    def body(self):
        for index, block in enumerate(self.blocks):
            kind = block[0]
            following = self.blocks[index + 1][0] if index + 1 < len(self.blocks) else ""
            if kind == "h1":
                self.paragraph(block[1], "Heading 1")
            elif kind == "h2":
                self.paragraph(block[1], "Heading 2")
            elif kind == "p":
                paragraph = self.paragraph(block[1])
                # A lead-in stays with its list or table, so it is not left alone.
                if block[1].endswith(":") or following in ("table", "steps", "image"):
                    paragraph.paragraph_format.keep_with_next = True
            elif kind == "note":
                self.paragraph(block[1], "Note")
            elif kind == "bullets":
                self.listing(block[1], self.numbering.bullet)
            elif kind == "steps":
                self.listing(block[1], self.numbering.decimal)
            elif kind == "table":
                self.table(block[1], block[2])
            elif kind == "image":
                self.picture(block[1])
            else:
                raise ValueError(f"unknown block kind: {kind}")

    def build(self, path):
        self.title_block()
        self.toc()
        self.body()
        set_properties(self.doc, self.meta)
        self.doc.save(path)


def picture_spec(key, language):
    """(source file, crop box, width) of a picture for the given guide language."""
    if language == "en-US" and key in PICTURES_EN:
        return PICTURES_EN[key]
    return PICTURES[key]


def picture_path(key, language):
    source = picture_spec(key, language)[0]
    if language == "en-US" and key not in SHARED_PICTURES:
        return IMAGES_DIR / "en" / source
    return IMAGES_DIR / source


def draw_markers(image):
    """Draw red letter circles on the full screenshot."""
    draw = ImageDraw.Draw(image)
    try:
        font = ImageFont.truetype("segoeuib.ttf", 22)
    except OSError:
        font = ImageFont.load_default(22)
    for letter, (x, y) in MARKERS.items():
        draw.ellipse((x - 17, y - 17, x + 17, y + 17), fill="#D92D20", outline="white", width=2)
        draw.text((x, y), letter, font=font, fill="white", anchor="mm")


def read_version():
    """The application version has a single source: project(VERSION) in CMakeLists.txt."""
    text = (ROOT / "CMakeLists.txt").read_text(encoding="utf-8")
    match = re.search(r"project\s*\([^)]*?VERSION\s+([0-9][0-9.]*)", text)
    if not match:
        raise SystemExit("No VERSION found in project() of CMakeLists.txt")
    return match.group(1)


def with_version(value, version):
    """Replace the {version} placeholder in every string of a content structure."""
    if isinstance(value, str):
        return value.replace("{version}", version)
    if isinstance(value, (list, tuple)):
        return type(value)(with_version(item, version) for item in value)
    if isinstance(value, dict):
        return {key: with_version(item, version) for key, item in value.items()}
    return value


def check_pictures():
    """Fail before writing anything if a screenshot listed in PICTURES is missing."""
    paths = {picture_path(key, language) for key in PICTURES for language in ("ru-RU", "en-US")}
    missing = sorted(str(path.relative_to(IMAGES_DIR)) for path in paths if not path.is_file())
    if missing:
        raise SystemExit(f"Screenshots missing in {IMAGES_DIR}: {', '.join(missing)}")


def set_properties(doc, meta):
    props = doc.core_properties
    props.title = meta["title"]
    props.author = "centerAI.eu"
    props.last_modified_by = "centerAI.eu"
    props.language = meta["lang"]
    props.comments = ""
    props.subject = "Model Shots " + read_version()
    props.keywords = ""
    props.revision = 1
    # The python-docx template carries an old creation date.
    now = datetime.now(timezone.utc).replace(microsecond=0)
    props.created = now
    props.modified = now


def structure(blocks):
    """Language independent shape of the content, used to keep both guides in step."""
    shape = []
    for block in blocks:
        kind = block[0]
        if kind in ("bullets", "steps"):
            shape.append((kind, [i[1] if isinstance(i, tuple) else "" for i in block[1]]))
        elif kind == "table":
            shape.append((kind, len(block[1]), len(block[2])))
        elif kind == "image":
            shape.append(block)
        else:
            shape.append((kind,))
    return shape


def check_parity():
    """Both languages must have the same blocks."""
    ru = structure(user_guide_ru.BLOCKS)
    en = structure(user_guide_en.BLOCKS)
    if ru != en:
        for index, (a, b) in enumerate(zip(ru, en)):
            if a != b:
                raise SystemExit(f"RU and EN structure differ at block {index}: {a} / {b}")
        raise SystemExit(f"RU and EN have different block counts: {len(ru)} / {len(en)}")


# Starts a private hidden Word instance and quits only that instance.
TOC_SCRIPT = r"""
$ErrorActionPreference = 'Stop'
$word = New-Object -ComObject Word.Application
$doc = $null
try {
    $word.Visible = $false
    $word.DisplayAlerts = 0
    $doc = $word.Documents.Open($env:GUIDE_PATH, $false, $false, $false)
    $doc.TablesOfContents.Item(1).Update()
    $doc.Save()
} finally {
    if ($doc) { $doc.Close($false) }
    if ($word.Documents.Count -eq 0) { $word.Quit() }
    [void][Runtime.InteropServices.Marshal]::ReleaseComObject($word)
}
"""


# Read-only open in a private hidden Word instance; 17 = wdExportFormatPDF.
PDF_SCRIPT = r"""
$ErrorActionPreference = 'Stop'
$word = New-Object -ComObject Word.Application
$doc = $null
try {
    $word.Visible = $false
    $word.DisplayAlerts = 0
    $doc = $word.Documents.Open($env:GUIDE_PATH, $false, $true, $false)
    # Arguments after the format: no open, print quality, whole document, content only,
    # include document properties (title, author), keep IRM, bookmarks from headings.
    $doc.ExportAsFixedFormat($env:PDF_PATH, 17, $false, 0, 0, 1, 1, 0, $true, $true, 1)
} finally {
    if ($doc) { $doc.Close($false) }
    if ($word.Documents.Count -eq 0) { $word.Quit() }
    [void][Runtime.InteropServices.Marshal]::ReleaseComObject($word)
}
"""


def run_word(script, **variables):
    subprocess.run(["powershell", "-NoProfile", "-NonInteractive", "-Command", script],
                   check=True, env={**os.environ, **variables}, timeout=300)


def export_pdf(path):
    target = path.with_suffix(".pdf")
    run_word(PDF_SCRIPT, GUIDE_PATH=str(path), PDF_PATH=str(target))
    return target


def update_toc(path, meta):
    run_word(TOC_SCRIPT, GUIDE_PATH=str(path))
    # Word writes the local user's name into the file: restore the publisher.
    doc = Document(path)
    set_properties(doc, meta)
    doc.save(path)


def main():
    parser = argparse.ArgumentParser(description="Generate the Model Shots user guides.")
    parser.add_argument("--update-toc", action="store_true",
                        help="fill the table of contents with the installed Microsoft Word")
    parser.add_argument("--pdf", action="store_true",
                        help="also export each guide to PDF with the installed Microsoft Word")
    parser.add_argument("--out-dir", type=Path, default=DOCS_DIR, help="output folder (default: docs)")
    args = parser.parse_args()
    logging.basicConfig(level=logging.INFO, format="%(levelname)s %(message)s")

    check_pictures()
    check_parity()
    args.out_dir.mkdir(parents=True, exist_ok=True)
    for content in (user_guide_ru, user_guide_en):
        path = (args.out_dir / content.META["output"]).resolve()
        Writer(content).build(path)
        if args.update_toc:
            update_toc(path, content.META)
        log.info("written %s", path)
        if args.pdf:
            log.info("written %s", export_pdf(path))


if __name__ == "__main__":
    main()
