#!/usr/bin/env python3
"""Lint for UI code built on ktechpit-style.

  scripts/ui_lint.py <dir or file>...

Fails on:
  - spacing written as a raw number: setSpacing(6), addSpacing(12), setContentsMargins(8, ...).
    Use the tokens (gap::, pad::, size::) or scaled(px) so the layout follows the text size.
    0 and 1 are allowed.
  - a QDialogButtonBox, whose button order follows the platform: use the sheet's foot.
  - a dialog window: a class derived from QDialog, a QDialog made in place, QMessageBox,
    QInputDialog, QProgressDialog, QErrorMessage, QWizard, QColorDialog or QFontDialog. Questions,
    forms and messages go in a sheet inside the window. The system's own dialogs for opening and
    saving files and for printing are the exception: QFileDialog, QPrintDialog,
    QPrintPreviewDialog and QPageSetupDialog pass, and so do classes derived from them.
    A line that ends in "// ui_lint: dialog allowed: <why>" passes too.

  - a QLabel made in place whose text format is never set: a QLabel guesses rich text, so a name
    from outside the app shows tags as bold, links or pictures. Use label() or ElidedLabel, or
    call setTextFormat on it (Qt::PlainText, or Qt::RichText for markup the app wrote).
  - a tooltip given anything but fixed words: tooltips guess rich text too. Pass outside text
    through plainTip() (tipWithKey and tipWithKeys do it), or a variable set from one of them.
  - an em dash or en dash anywhere.

  scripts/ui_lint.py --self-test   checks the dialog and rich text rules against their samples.
"""
import pathlib
import re
import sys

CALL = re.compile(
    r"\b(setSpacing|addSpacing|setContentsMargins|setHorizontalSpacing|setVerticalSpacing|"
    r"setFixedHeight|setFixedWidth|setMinimumHeight|setMinimumWidth)\s*\(")
NUMBER = re.compile(r"(?<![\w.])(\d+)(?![\w.])")
SOURCES = {".cpp", ".h", ".hpp"}
TEXTS = SOURCES | {".md", ".txt", ".cmake", ".py", ".sh", ".svg"}
DASHES = ("\u2014", "\u2013")
SYSTEM_DIALOGS = ("QFileDialog", "QPrintDialog", "QPrintPreviewDialog", "QPageSetupDialog")
WINDOW_DIALOGS = ("QMessageBox", "QInputDialog", "QProgressDialog", "QErrorMessage", "QWizard", "QColorDialog",
                  "QFontDialog")
DIALOG_WORD = re.compile(r"\b(" + "|".join(WINDOW_DIALOGS) + r")\b")
# QDialog itself, but not the result codes that the system dialogs return.
PLAIN_DIALOG = re.compile(r"\bQDialog\b(?!\s*::\s*(Accepted|Rejected|DialogCode)\b)")
DERIVED = re.compile(r"\b(?:class|struct)\s+(\w+)[^;{]*?:\s*(?:public|protected|private)?\s*(Q\w*Dialog|QMessageBox|QWizard)\b")
ALLOWED = "ui_lint: dialog allowed:"
SHEET = "put it in a sheet inside the window; only file and print dialogs are the system's own"


def code_of(line):
    """The line without a trailing // comment (good enough: UI code has no // inside strings here)."""
    cut = line.find("//")
    return line if cut < 0 else line[:cut]


LABEL_MADE = re.compile(r"\bnew\s+QLabel\s*\(|\bQLabel\s+(\w+)\s*[({]")
TIP_CALL = re.compile(r"\b(?:->|\.)?setToolTip\s*\(")
FIXED_WORDS = re.compile(
    r'^(?:tr\s*\(\s*"(?:[^"\\]|\\.)*"\s*\)|QCoreApplication::translate\s*\(\s*"[^"]*"\s*,\s*"(?:[^"\\]|\\.)*"\s*\)|'
    r'u?"(?:[^"\\]|\\.)*"(?:_s)?|QString\s*\(\s*\)|\{\s*\})$')
PLAIN_CALL = re.compile(r"^(?:[\w:]*::)?(?:plainTip|tipWithKey|tipWithKeys)\s*\(")
PLAIN = "a QLabel guesses rich text: use label() or ElidedLabel, or set its text format"
TIP = "a tooltip guesses rich text: pass the words through plainTip()"


def top_level_branches(expression):
    """The values a tooltip may take: the branches of a top-level ?: or the whole."""
    depth = 0
    quoted = False
    parts = []
    start = 0
    i = 0
    while i < len(expression):
        ch = expression[i]
        if quoted:
            if ch == "\\":
                i += 1
            elif ch == '"':
                quoted = False
        elif ch == '"':
            quoted = True
        elif ch in "([{":
            depth += 1
        elif ch in ")]}":
            depth -= 1
        elif depth == 0 and ch in "?:" and expression[i:i + 2] != "::" and expression[max(0, i - 1):i + 1] != "::":
            parts.append(expression[start:i])
            start = i + 1
        i += 1
    parts.append(expression[start:])
    # In "a ? b : c" the first part is the condition.
    return [p.strip() for p in (parts[1:] if len(parts) > 1 else parts)]


def split_top_level(args):
    parts, depth, quoted, start = [], 0, False, 0
    for i, ch in enumerate(args):
        if quoted:
            if ch == '"' and args[i - 1] != "\\":
                quoted = False
        elif ch == '"':
            quoted = True
        elif ch in "([{":
            depth += 1
        elif ch in ")]}":
            depth -= 1
        elif ch == "," and depth == 0:
            parts.append(args[start:i])
            start = i + 1
    parts.append(args[start:])
    return parts


def rich_text_faults(text, where):
    faults = []
    for match in LABEL_MADE.finditer(text):
        number = text.count("\n", 0, match.start()) + 1
        line = text.splitlines()[number - 1]
        if line.lstrip().startswith(("//", "*", "#include")):
            continue
        given = arguments(text, match.end()) if text[match.end() - 1] in "({" else ""
        first = split_top_level(given)[0].strip() if given else ""
        if first and FIXED_WORDS.match(first):
            continue  # Fixed words of the app's own.
        name = match.group(1)
        if name is None:
            before = text[text.rfind("\n", 0, match.start()) + 1:match.start()]
            named = re.search(r"(\w+)\s*(?:=|\()\s*$", before)
            name = named.group(1) if named else None
        if name is None or not re.search(r"\b" + re.escape(name) + r"\s*(?:->|\.)\s*setTextFormat\s*\(", text):
            faults.append(f"{where}:{number}: {PLAIN}")
    for match in TIP_CALL.finditer(text):
        number = text.count("\n", 0, match.start()) + 1
        line = text.splitlines()[number - 1]
        if line.lstrip().startswith(("//", "*")) or re.search(r"\bvoid\s+\w*setToolTip", line):
            continue
        value = arguments(text, match.end()).strip()
        for branch in top_level_branches(value):
            if not branch or FIXED_WORDS.match(branch) or PLAIN_CALL.match(branch):
                continue
            variable = re.fullmatch(r"\w+", branch)
            if variable and re.search(r"\b" + branch + r"\s*=\s*[^;]*\b(?:plainTip|tipWithKey|tipWithKeys)\s*\(",
                                      text):
                continue
            faults.append(f"{where}:{number}: {TIP}")
            break
    return faults


def dialog_faults(text, where):
    faults = []
    for number, line in enumerate(text.splitlines(), 1):
        if ALLOWED in line:
            continue
        code = code_of(line)
        derived = DERIVED.search(code)
        if derived:
            if derived.group(2) not in SYSTEM_DIALOGS:
                faults.append(f"{where}:{number}: {derived.group(1)} is a {derived.group(2)}: {SHEET}")
            continue
        word = DIALOG_WORD.search(code)
        if word:
            faults.append(f"{where}:{number}: {word.group(1)}: {SHEET}")
        elif PLAIN_DIALOG.search(code):
            faults.append(f"{where}:{number}: QDialog: {SHEET}")
    return faults


SAMPLES = (
    (1, "class ExportDialog : public QDialog"),
    (1, "class Ask final : public QMessageBox {"),
    (1, "class Steps : public QWizard"),
    (1, 'QMessageBox::warning(this, tr("Oops"), text);'),
    (1, "#include <QMessageBox>"),
    (1, "#include <QDialog>"),
    (1, "auto* box = new QDialog(this);"),
    (1, "QDialog box(this);"),
    (1, 'const QString name = QInputDialog::getText(this, title, label);'),
    (1, "QProgressDialog progress(text, cancel, 0, total, this);"),
    (1, "const QColor picked = QColorDialog::getColor(colour, this);"),
    (0, "#include <QFileDialog>"),
    (0, 'const QString path = QFileDialog::getOpenFileName(this, tr("Open"));'),
    (0, "QPrintDialog dialog(&printer, this);"),
    (0, "if (dialog.exec() == QDialog::Accepted) {"),
    (0, "class SaveAs : public QFileDialog"),
    (0, "QPrintPreviewDialog preview(&printer, this);"),
    (0, "QPageSetupDialog setup(&printer, this);"),
    (0, "// QMessageBox is not used here: the question is a sheet"),
    (0, "QColorDialog::getColor(colour, this); // ui_lint: dialog allowed: the desktop's colour picker"),
    (0, "class Sheet : public QFrame"),
    (0, "auto* buttons = new QDialogButtonRow(this);"),
)

RICH_SAMPLES = (
    (1, "auto* name = new QLabel(station.name, this);"),
    (1, "row->addWidget(new QLabel(text, this));"),
    (1, "QLabel heading(title);"),
    (0, "auto* name = new QLabel(this);\nname->setTextFormat(Qt::PlainText);"),
    (0, ", m_words(new QLabel(this))\n{\n    m_words->setTextFormat(Qt::RichText);"),
    (0, "#include <QLabel>"),
    (0, 'auto* done = new QLabel(u"Everything saved"_s, this);'),
    (0, 'column->addWidget(new QLabel(tr("Saved")));'),
    (1, 'auto* done = new QLabel(tr("Saved %1").arg(name), this);'),
    (0, "QLabel* label(const QString& text);"),
    (1, "setToolTip(station.name);"),
    (1, "m_title->setToolTip(name);"),
    (1, 'm_volume->setToolTip(tr("Volume %1%").arg(value));'),
    (1, 'row->setToolTip(cut ? m_name : QString());'),
    (0, 'm_add->setToolTip(tr("Add a station"));'),
    (0, 'setToolTip(u"Example"_s);'),
    (0, "setToolTip(QString());"),
    (0, "setToolTip({});"),
    (0, "setToolTip(plainTip(station.name));"),
    (0, "setToolTip(tk::ui::plainTip(station.name));"),
    (0, 'setToolTip(tipWithKey(name, QKeySequence(Qt::Key_Space)));'),
    (0, 'm_open->setToolTip(narrow ? tr("Open folder") : QString());'),
    (0, 'm_close->setToolTip(QCoreApplication::translate("tk::ui", "Close"));'),
    (0, "const QString tip = cut ? plainTip(text()) : QString();\nsetToolTip(tip);"),
)


def self_test():
    wrong = 0
    for expected, sample in SAMPLES:
        found = len(dialog_faults(sample, "sample"))
        if found != expected:
            wrong += 1
            print(f"expected {expected} faults, found {found}: {sample}")
    for expected, sample in RICH_SAMPLES:
        found = len(rich_text_faults(sample, "sample"))
        if found != expected:
            wrong += 1
            print(f"expected {expected} faults, found {found}: {sample}")
    print(f"{len(SAMPLES) + len(RICH_SAMPLES)} samples checked, {wrong} wrong")
    return 1 if wrong else 0


def arguments(text, start):
    depth = 1
    i = start
    while i < len(text) and depth:
        if text[i] == "(":
            depth += 1
        elif text[i] == ")":
            depth -= 1
        i += 1
    return text[start:i - 1]


def without_calls(args):
    """Drops what is inside scaled(...) and other calls: only bare numbers count."""
    out = []
    depth = 0
    for ch in args:
        if ch == "(":
            depth += 1
        elif ch == ")":
            depth -= 1
        elif depth == 0:
            out.append(ch)
    return "".join(out)


def lint(path):
    faults = []
    text = path.read_text(encoding="utf-8", errors="replace")
    for number, line in enumerate(text.splitlines(), 1):
        if any(dash in line for dash in DASHES):
            faults.append(f"{path}:{number}: an em dash or en dash")
    if path.suffix not in SOURCES:
        return faults
    for match in CALL.finditer(text):
        line = text.count("\n", 0, match.start()) + 1
        bare = without_calls(arguments(text, match.end()))
        raw = [n for n in NUMBER.findall(bare) if int(n) > 1]
        if raw:
            faults.append(f"{path}:{line}: {match.group(1)} with a raw {', '.join(raw)}: use a token or scaled()")
    for number, line in enumerate(text.splitlines(), 1):
        if "QDialogButtonBox" in line:
            faults.append(f"{path}:{number}: QDialogButtonBox: use the sheet's foot (Cancel, then the main button)")
    faults += dialog_faults(text, path)
    faults += rich_text_faults(text, path)
    return faults


def main(argv):
    if len(argv) < 2:
        print(__doc__)
        return 2
    if argv[1] == "--self-test":
        return self_test()
    faults = []
    count = 0
    for root in argv[1:]:
        root = pathlib.Path(root)
        files = [root] if root.is_file() else sorted(p for p in root.rglob("*") if p.is_file())
        for path in files:
            if path.suffix in TEXTS and path.name != "ui_lint.py":
                count += 1
                faults += lint(path)
    for fault in faults:
        print(fault)
    print(f"{count} files checked, {len(faults)} faults")
    return 1 if faults else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
