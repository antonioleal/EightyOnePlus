#!/usr/bin/env python3
"""Generate C++ that builds a headless VCL form from its .dfm file.

C++ Builder stores a form's controls and their initial state in a .dfm
resource (text, or binary "TPF0").  At run time the VCL creates the controls
from it before the form's constructor body runs.  The port does the
same with the plain-data controls of port/compat/vcl_model.h:

    dfm2cpp.py --dfm HW_.dfm --header HW_.h --class THW \
               --include HW_.h --out HW_dfm.cpp

writes   void InitialiseComponents(THW* form);   // create + set properties
         void FormCreated(THW* form);            // runs the OnCreate handler

Only components declared as members of the class in --header are created
(facade headers declare just what the core uses).  Properties that the model
has are set; event properties are bound when the handler is declared with a
matching signature.  Unsupported component types are an error.
"""
import argparse
import os
import re
import struct
import sys

# --------------------------------------------------------------- model --

# model category of each supported VCL class
CATEGORY = {
    "TLabel": "label", "TButton": "button", "TGroupBox": "control",
    "TPanel": "control", "TBevel": "bevel", "TImage": "image",
    "TTabSheet": "tabsheet", "TPageControl": "pagecontrol",
    "TCheckBox": "checkbox", "TRadioButton": "checkbox",
    "TMenuItem": "menuitem",
    "TSpeedButton": "speedbutton", "TOffice97Button": "speedbutton",
    "TToolButton": "toolbutton", "TToolBar": "toolbar",
    "TEdit": "edit", "TComboBox": "combobox", "TListBox": "listbox",
    "TTrackBar": "range", "TScrollBar": "range", "TUpDown": "updown",
    "TProgressBar": "progress",
    "TStatusBar": "control",
    "TStringGrid": "grid",
    "TPopupMenu": "popup",
    "TMainMenu": "popup",
    "TImageList": "component",
    "TTimer": "timer",
    "TOpenDialog": "dialog", "TSaveDialog": "dialog",
    "TMemo": "memo", "TShape": "shape", "TRichEdit": "memo",
    "TListView": "listview",
    "TComPort": "comport", "TClientSocket": "socket",
}

CONTROL_PROPS = {"Left", "Top", "Width", "Height", "Enabled", "Visible",
                 "Caption", "Hint", "ShowHint", "TabOrder", "Anchors", "Tag"}
PROPS = {
    "control": CONTROL_PROPS,
    "label": CONTROL_PROPS | {"WordWrap", "AutoSize"},
    "button": CONTROL_PROPS | {"ModalResult"},
    "tabsheet": CONTROL_PROPS | {"TabVisible"},
    "pagecontrol": CONTROL_PROPS | {"ActivePage"},
    "checkbox": CONTROL_PROPS | {"Checked", "State", "AllowGrayed"},
    "menuitem": CONTROL_PROPS | {"Checked", "RadioItem", "GroupIndex", "AutoCheck", "ShortCut"},
    "speedbutton": CONTROL_PROPS | {"Down", "GroupIndex", "AllowAllUp"},
    "toolbutton": CONTROL_PROPS | {"Down", "GroupIndex", "AllowAllUp", "ImageIndex", "AutoSize"},
    "toolbar": CONTROL_PROPS | {"ButtonWidth", "ButtonHeight", "ShowCaptions"},
    "listview": CONTROL_PROPS | {"RowSelect", "ReadOnly"},
    "edit": CONTROL_PROPS | {"Text", "MaxLength", "ReadOnly"},
    "combobox": CONTROL_PROPS | {"Style", "Items.Strings", "Text", "ItemIndex",
                                 "ItemHeight", "DropDownCount", "Sorted"},
    "range": CONTROL_PROPS | {"Min", "Max", "Position"},
    "bevel": CONTROL_PROPS,
    "memo": CONTROL_PROPS | {"ReadOnly", "WordWrap"},
    "shape": CONTROL_PROPS,
    "comport": {"Port", "CustomBaudRate"},
    "updown": CONTROL_PROPS | {"Min", "Max", "Position", "Increment", "Wrap"},
    "progress": CONTROL_PROPS | {"Min", "Max", "Position"},
    "socket": {"Port", "Host"},
    "listbox": CONTROL_PROPS | {"Items.Strings", "ItemIndex", "Sorted", "ItemHeight"},
    "image": CONTROL_PROPS | {"Stretch", "Center", "Transparent", "AutoSize"},
    "grid": CONTROL_PROPS | {"RowCount", "ColCount", "FixedRows", "FixedCols", "DefaultDrawing",
                             "DefaultRowHeight", "DefaultColWidth", "GridLineWidth"},
    "popup": set(),
    "component": set(),
    "timer": {"Enabled", "Interval"},
    "dialog": {"FileName", "Filter", "InitialDir", "Title", "DefaultExt", "FilterIndex"},
    "form": {"Caption", "Left", "Top", "Width", "Height", "ClientWidth", "ClientHeight", "AutoSize"},
}
# events bound with a (TObject*) handler
NOTIFY_EVENTS = {"OnClick", "OnChange", "OnExit", "OnDblClick", "OnTimer", "OnTxEmpty", "OnBreak"}
# other events: property -> (handler kind, lambda parameters, call arguments)
SPECIAL_EVENTS = {
    "OnSelectCell": ("selectcell", "TObject* s, int c, int r, bool& ok", "s, c, r, ok"),
    "OnDrawCell": ("drawcell", "TObject* s, int c, int r, TRect& rc, TGridDrawState st", "s, c, r, rc, st"),
    "OnContextPopup": ("contextpopup", "TObject* s, TPoint& p, bool& h", "s, p, h"),
    "OnRxChar": ("rxchar", "TObject* s, int n", "s, n"),
    "OnChangingEx": ("changingex", "TObject* s, bool& a, short v, TUpDownDirection d", "s, a, v, d"),
    "OnKeyPress": ("keypress", "TObject* s, char& k", "s, k"),
    "OnSelectItem": ("selectitem", "TObject* s, TListItem* i, bool sel", "s, i, sel"),
    "OnEditing": ("editing", "TObject* s, TListItem* i, bool& allow", "s, i, allow"),
    "OnCTSChange": ("boolchange", "TObject* s, bool on", "s, on"),
    "OnDSRChange": ("boolchange", "TObject* s, bool on", "s, on"),
    "OnMouseDown": ("mousebutton", "TObject* s, TMouseButton b, TShiftState sh, int x, int y", "s, b, sh, x, y"),
    "OnMouseUp": ("mousebutton", "TObject* s, TMouseButton b, TShiftState sh, int x, int y", "s, b, sh, x, y"),
    "OnError": ("socketerror", "TObject* s, TCustomWinSocket* k, TErrorEvent e, int& c", "s, k, e, c"),
}
# bitmap properties shown by the GUI (first one present wins)
GLYPH_PROPS = ("Glyph.Data", "InactiveGlyph.Data")
FORM_NOTIFY_EVENTS = {"OnShow", "OnResize", "OnPaint", "OnClick"}


class Obj:
    """One component of the form tree: its name, VCL class, properties
    (name -> (kind, value), kind one of str int bool float ident set list
    collection binary null) and child components."""

    def __init__(self, name, cls):
        self.name, self.cls = name, cls
        self.props = {}
        self.children = []


# ---------------------------------------------------------- text dfm --

class TextDfm:
    """Parser for text .dfm files ("object Form1: TForm1 ... end")."""

    TOKEN = re.compile(r"""
        (?P<ws>\s+) |
        (?P<str>(?:'(?:[^']|'')*'|\#\d+)+) |
        (?P<num>[-+]?\d+\.\d+(?:[eE][-+]?\d+)?|[-+]?\$?[0-9A-Fa-f]+(?![\w.])) |
        (?P<ident>[A-Za-z_][\w.]*) |
        (?P<sym>[=:()\[\]{},<>+])
    """, re.X)

    def __init__(self, text):
        self.toks = []
        pos = 0
        while pos < len(text):
            if text[pos] == '{':                   # binary data block
                end = text.index('}', pos)
                self.toks.append(("binary", re.sub(r"\s+", "", text[pos + 1:end])))
                pos = end + 1
                continue
            m = self.TOKEN.match(text, pos)
            if not m:
                raise SystemExit(f"dfm: cannot parse near: {text[pos:pos + 40]!r}")
            pos = m.end()
            kind = m.lastgroup
            if kind != "ws":
                self.toks.append((kind, m.group(kind)))
        self.i = 0

    def peek(self, k=0):
        """The token k places ahead, as (kind, text); (None, None) past the end."""
        return self.toks[self.i + k] if self.i + k < len(self.toks) else (None, None)

    def next(self):
        """The next token, consumed."""
        t = self.toks[self.i]
        self.i += 1
        return t

    def expect(self, value):
        """Consumes a token, which must be 'value' (else exits with an error)."""
        k, v = self.next()
        if v != value:
            raise SystemExit(f"dfm: expected {value!r}, got {v!r}")

    @staticmethod
    def string(tok):
        """A Delphi string token ('it''s'#13#10) as a Python string."""
        out = []
        for m in re.finditer(r"'((?:[^']|'')*)'|#(\d+)", tok):
            out.append(m.group(1).replace("''", "'") if m.group(1) is not None else chr(int(m.group(2))))
        return "".join(out)

    def value(self):
        """The next property value, as (kind, value)."""
        k, v = self.next()
        if k == "str":
            s = self.string(v)
            while self.peek()[1] == "+":           # 'a' + 'b' continuation
                self.next()
                s += self.string(self.next()[1])
            return ("str", s)
        if k == "num":
            if "." in v:
                return ("float", float(v))
            return ("int", int(v[1:], 16) if v.startswith("$") else int(v))
        if k == "ident":
            if v in ("True", "False"):
                return ("bool", v == "True")
            return ("ident", v)
        if k == "binary":
            return ("binary", v)
        if v == "(":
            items = []
            while self.peek()[1] != ")":
                items.append(self.value())
            self.next()
            return ("list", items)
        if v == "[":
            names = []
            while self.peek()[1] != "]":
                kk, vv = self.next()
                if vv != ",":
                    names.append(vv)
            self.next()
            return ("set", names)
        if v == "<":                               # collection: its items' properties
            items = []
            while self.peek()[1] != ">":
                kk, vv = self.next()
                if vv != "item":
                    raise SystemExit(f"dfm: expected 'item', got {vv!r}")
                props = {}
                while self.peek()[1] != "end":
                    name = self.next()[1]
                    self.expect("=")
                    props[name] = self.value()
                self.next()
                items.append(props)
            self.next()
            return ("collection", items)
        raise SystemExit(f"dfm: unexpected value token {v!r}")

    def obj(self):
        """The next "object Name: TClass ... end" block, with its children, as an Obj."""
        k, v = self.next()
        if v not in ("object", "inherited", "inline"):
            raise SystemExit(f"dfm: expected 'object', got {v!r}")
        name = self.next()[1]
        self.expect(":")
        o = Obj(name, self.next()[1])
        while True:
            k, v = self.peek()
            if v == "end":
                self.next()
                return o
            if v in ("object", "inherited", "inline"):
                o.children.append(self.obj())
                continue
            prop = self.next()[1]
            self.expect("=")
            o.props[prop] = self.value()


# -------------------------------------------------------- binary dfm --

class BinaryDfm:
    """Parser for binary .dfm data ("TPF0" streams), as C++ Builder writes
    them by default."""

    def __init__(self, data):
        if data[:4] != b"TPF0":
            raise SystemExit("dfm: not a binary form")
        self.d, self.i = data, 4

    def byte(self):
        """The next byte."""
        b = self.d[self.i]
        self.i += 1
        return b

    def unpack(self, fmt):
        """The next value in struct format 'fmt' (little-endian)."""
        n = struct.calcsize(fmt)
        v = struct.unpack_from(fmt, self.d, self.i)[0]
        self.i += n
        return v

    def sstr(self):
        """A short string: a length byte, then Latin-1 characters."""
        n = self.byte()
        s = self.d[self.i:self.i + n].decode("latin-1")
        self.i += n
        return s

    def value(self):
        """The next property value (a type byte, then the data), as (kind, value)."""
        t = self.byte()
        if t == 0: return ("null", None)
        if t == 1:
            items = []
            while self.d[self.i] != 0:
                items.append(self.value())
            self.i += 1
            return ("list", items)
        if t == 2: return ("int", self.unpack("<b"))
        if t == 3: return ("int", self.unpack("<h"))
        if t == 4: return ("int", self.unpack("<i"))
        if t == 5:
            self.i += 10
            return ("float", 0.0)
        if t == 6: return ("str", self.sstr())
        if t == 7: return ("ident", self.sstr())
        if t == 8: return ("bool", False)
        if t == 9: return ("bool", True)
        if t == 10:
            n = self.unpack("<I")
            data = self.d[self.i:self.i + n]
            self.i += n
            return ("binary", data.hex())
        if t == 11:
            names = []
            while True:
                s = self.sstr()
                if not s:
                    break
                names.append(s)
            return ("set", names)
        if t in (12, 20):
            n = self.unpack("<I")
            s = self.d[self.i:self.i + n].decode("latin-1" if t == 12 else "utf-8")
            self.i += n
            return ("str", s)
        if t == 13: return ("ident", "nil")
        if t == 14:
            while self.d[self.i] != 0:
                if self.d[self.i] in (2, 3, 4):
                    self.value()
                self.expect_list_item()
            self.i += 1
            return ("collection", None)
        if t == 15:
            self.i += 4
            return ("float", 0.0)
        if t in (16, 17, 19):
            self.i += 8
            return ("int", 0)
        if t == 18:
            n = self.unpack("<I")
            s = self.d[self.i:self.i + 2 * n].decode("utf-16-le")
            self.i += 2 * n
            return ("str", s)
        raise SystemExit(f"dfm: unknown binary value type {t}")

    def expect_list_item(self):
        """Skips one collection item (its properties, up to the 0 terminator)."""
        self.byte()                              # vaList
        while self.d[self.i] != 0:
            self.sstr()
            self.value()
        self.i += 1

    def obj(self):
        """The next component (flags, class, name, properties, children) as an Obj."""
        flags = 0
        if self.d[self.i] & 0xF0 == 0xF0:
            flags = self.byte() & 0x0F
            if flags & 2:
                self.value()                     # child position
        cls = self.sstr()
        o = Obj(self.sstr(), cls)
        while self.d[self.i] != 0:
            prop = self.sstr()
            o.props[prop] = self.value()
        self.i += 1
        while self.d[self.i] != 0:
            o.children.append(self.obj())
        self.i += 1
        return o


def load_dfm(path):
    """The form tree (the root Obj) of a text or binary .dfm file."""
    data = open(path, "rb").read()
    # Binary forms may carry a 16-bit resource header (0xFF ...) before TPF0.
    if data[:4] == b"TPF0" or (data[:1] == b"\xff" and b"TPF0" in data[:64]):
        return BinaryDfm(data[data.index(b"TPF0"):]).obj()
    return TextDfm(data.decode("latin-1")).obj()


# ------------------------------------------------------------ header --

PUBLISHED = set()     # component members (__published) of the class


def parse_header(path, cls):
    """The members and event handlers class 'cls' declares in 'path'.

    Returns (members, handlers): members maps a component member's name to
    its type ("TButton"), handlers a method's name to its signature kind
    ("notify", "close", "mousebutton" ... see SPECIAL_EVENTS).  The
    __published members are also added to PUBLISHED.
    """
    text = open(path, encoding="latin-1").read()
    text = re.sub(r"//[^\n]*", "", text)
    text = re.sub(r"/\*.*?\*/", "", text, flags=re.S)
    m = re.search(r"\bclass\s+" + re.escape(cls) + r"\b[^;{]*\{", text)
    if not m:
        raise SystemExit(f"{path}: class {cls} not found")
    depth, i = 1, m.end()
    while depth:
        depth += {"{": 1, "}": -1}.get(text[i], 0)
        i += 1
    body = text[m.end():i - 1]

    members = {}
    # Members after private:/protected:/public: are the form's own
    # (e.g. TSoundOutput's TCanvas* Img), not .dfm components.
    published = re.sub(r"\b(?:private|protected|public)\s*:.*?(?=\b__published\s*:|$)", "", body, flags=re.S)
    for mm in re.finditer(r"^\s*(T\w+)\s+(\*\s*\w+(?:\s*,\s*\*\s*\w+)*)\s*;", body, re.M):
        for name in re.findall(r"\*\s*(\w+)", mm.group(2)):
            members[name] = mm.group(1)
    for mm in re.finditer(r"^\s*(T\w+)\s+(\*\s*\w+(?:\s*,\s*\*\s*\w+)*)\s*;", published, re.M):
        for name in re.findall(r"\*\s*(\w+)", mm.group(2)):
            PUBLISHED.add(name)

    handlers = {}
    # void NotPorted(const char* handler): receives events whose handler the
    # class does not (yet) declare.
    if re.search(r"\bvoid\s+NotPorted\s*\(\s*const\s+char\s*\*", body):
        handlers["NotPorted"] = "notported"
    for mm in re.finditer(r"\bvoid\s+(?:__fastcall\s+)?(\w+)\s*\(([^)]*)\)\s*;", body):
        args = re.sub(r"\s+", " ", mm.group(2)).strip()
        if re.fullmatch(r"TObject ?\* ?\w*", args):
            handlers[mm.group(1)] = "notify"
        elif re.fullmatch(r"TObject ?\* ?\w*, ?TCloseAction ?& ?\w*", args):
            handlers[mm.group(1)] = "close"
        elif re.fullmatch(r"TObject ?\* ?\w*, ?int \w*, ?int \w*, ?bool ?& ?\w*", args):
            handlers[mm.group(1)] = "selectcell"
        elif re.fullmatch(r"TObject ?\* ?\w*, ?TPoint ?& ?\w*, ?bool ?& ?\w*", args):
            handlers[mm.group(1)] = "contextpopup"
        elif re.fullmatch(r"TObject ?\* ?\w*, ?TMouseButton \w*, ?TShiftState \w*, ?int \w*, ?int \w*", args):
            handlers[mm.group(1)] = "mousebutton"
        elif re.fullmatch(r"TObject ?\* ?\w*, ?TShiftState \w*, ?int \w*, ?int \w*", args):
            handlers[mm.group(1)] = "mousemove"
        elif re.fullmatch(r"TObject ?\* ?\w*, ?WORD ?& ?\w*, ?TShiftState \w*", args):
            handlers[mm.group(1)] = "key"
        elif re.fullmatch(r"TObject ?\* ?\w*, ?TUDBtnType \w*", args):
            handlers[mm.group(1)] = "udclick"
        elif re.fullmatch(r"TObject ?\* ?\w*, ?int \w*, ?int \w*, ?TRect ?& ?\w*, ?TGridDrawState \w*", args):
            handlers[mm.group(1)] = "drawcell"
        elif re.fullmatch(r"TObject ?\* ?\w*, ?TListItem ?\* ?\w*, ?bool \w*", args):
            handlers[mm.group(1)] = "selectitem"
        elif re.fullmatch(r"TObject ?\* ?\w*, ?TListItem ?\* ?\w*, ?bool ?& ?\w*", args):
            handlers[mm.group(1)] = "editing"
        elif re.fullmatch(r"TObject ?\* ?\w*, ?char ?& ?\w*", args):
            handlers[mm.group(1)] = "keypress"
        elif re.fullmatch(r"TObject ?\* ?\w*, ?TShiftState \w*, ?int \w*, ?TPoint ?& ?\w*, ?bool ?& ?\w*", args):
            handlers[mm.group(1)] = "mousewheel"
        elif re.fullmatch(r"TObject ?\* ?\w*, ?bool ?& ?\w*, ?short \w*, ?TUpDownDirection \w*", args):
            handlers[mm.group(1)] = "changingex"
        elif re.fullmatch(r"TObject ?\* ?\w*, ?bool \w*", args):
            handlers[mm.group(1)] = "boolchange"
        elif re.fullmatch(r"TObject ?\* ?\w*, ?TComErrors \w*", args):
            handlers[mm.group(1)] = "comerror"
        elif re.fullmatch(r"TObject ?\* ?\w*, ?int \w*", args):
            handlers[mm.group(1)] = "rxchar"
        elif re.fullmatch(r"TObject ?\* ?\w*, ?TCustomWinSocket ?\* ?\w*, ?TErrorEvent \w*, ?int ?& ?\w*", args):
            handlers[mm.group(1)] = "socketerror"
    return members, handlers


# ------------------------------------------------------------ emitter --

def cstr(s):
    """'s' as a C string literal (non-ASCII as \\x escapes, split from a
    following hex digit)."""
    out, prev_hex = [], False
    for ch in s:
        c = ord(ch)
        if ch in '"\\':
            out.append("\\" + ch)
        elif 32 <= c < 127:
            if prev_hex and ch in "0123456789abcdefABCDEF":
                out.append('" "')
            out.append(ch)
            prev_hex = False
            continue
        elif ch == "\n":
            out.append("\\n")
        elif ch == "\r":
            out.append("\\r")
        elif ch == "\t":
            out.append("\\t")
        else:
            out.append("\\x%02x" % (c & 0xFF))
            prev_hex = True
            continue
        prev_hex = False
    return '"' + "".join(out) + '"'


def cvalue(v):
    """A str, bool or int property value as a C++ expression."""
    kind, val = v
    if kind == "str":
        return f"AnsiString({cstr(val)})"
    if kind == "bool":
        return "true" if val else "false"
    if kind == "int":
        return str(val)
    raise ValueError


def emit(root, members, handlers, cls, includes):
    """The generated C++: InitialiseComponents() creating every declared
    component under 'root' with its properties, references and events
    bound, and FormCreated() running the form's OnCreate handler.  Exits
    with an error for unsupported components or members missing from the
    .dfm."""
    out = []
    w = out.append
    w("/* Generated by tools/dfm2cpp.py - do not edit. */")
    for inc in includes:
        w(f'#include "{inc}"')
    w("")
    w(f"void InitialiseComponents({cls}* form)")
    w("{")
    deferred, events, problems, glyphs = [], [], [], []

    # form properties.  A form saved with Width/Height only gets its client
    # size from them (the VCL derives it; frame and caption subtracted).
    if "ClientWidth" not in root.props and "Width" in root.props:
        w(f"        form->ClientWidth = {root.props['Width'][1]} - 8;")
    if "ClientHeight" not in root.props and "Height" in root.props:
        w(f"        form->ClientHeight = {root.props['Height'][1]} - 27;")
    if "Width" not in root.props and "ClientWidth" in root.props:
        w(f"        form->Width = {root.props['ClientWidth'][1]} + 8;")
    if "Height" not in root.props and "ClientHeight" in root.props:
        w(f"        form->Height = {root.props['ClientHeight'][1]} + 27;")
    w(f"        form->Name = {cstr(root.name)};")
    fc = root.props.get("Color")
    if fc and fc[0] == "ident" and fc[1].startswith("cl"):
        w(f"        form->Color = {fc[1]};")
    for prop, v in root.props.items():
        if prop in PROPS["form"] and v[0] in ("str", "int", "bool"):
            w(f"        form->{prop} = {cvalue(v)};")
        elif prop in FORM_NOTIFY_EVENTS and handlers.get(v[1]) == "notify":
            events.append(f"        form->{prop} = [form](TObject* s) {{ form->{v[1]}(s); }};")
        elif prop == "BorderStyle" and v[0] == "ident" and v[1] in ("bsSizeable", "bsSizeToolWin"):
            w("        form->Resizable = true;")
        elif prop == "BorderStyle" and v[0] == "ident" and v[1] == "bsNone":
            w("        form->Borderless = true;")
        elif prop == "OnClose" and handlers.get(v[1]) == "close":
            events.append(f"        form->OnClose = [form](TObject* s, TCloseAction& a) {{ form->{v[1]}(s, a); }};")
        elif prop in ("OnKeyDown", "OnKeyUp") and handlers.get(v[1]) == "key":
            events.append(f"        form->{prop} = [form](TObject* s, WORD& k, TShiftState sh) {{ form->{v[1]}(s, k, sh); }};")
        elif prop == "OnMouseMove" and handlers.get(v[1]) == "mousemove":
            events.append(f"        form->OnMouseMove = [form](TObject* s, TShiftState sh, int x, int y) {{ form->{v[1]}(s, sh, x, y); }};")
        elif prop in ("OnMouseDown", "OnMouseUp") and handlers.get(v[1]) == "mousebutton":
            events.append(f"        form->{prop} = [form](TObject* s, TMouseButton b, TShiftState sh, int x, int y) {{ form->{v[1]}(s, b, sh, x, y); }};")
        elif prop == "OnMouseWheel" and handlers.get(v[1]) == "mousewheel":
            events.append(f"        form->OnMouseWheel = [form](TObject* s, TShiftState sh, int d, TPoint& p, bool& h) {{ form->{v[1]}(s, sh, d, p, h); }};")
        elif prop == "PopupMenu" and v[0] == "ident":
            deferred.append(("form", "PopupMenu", v[1]))

    # The outer size always follows the client size with the frame above, so
    # that form code changing Width/Height (the VCL resizes the client area
    # by as much) is told apart from Windows' actual frame size.
    if "ClientWidth" in root.props or "Width" in root.props:
        w("        form->Width = form->ClientWidth + 8;")
    if "ClientHeight" in root.props or "Height" in root.props:
        w("        form->Height = form->ClientHeight + 27;")
    w("        form->MarkDesignSize();")

    # Every component of a supported type is created - declared members
    # are assigned to the form, the others (e.g. menu items the port does
    # not use by name) live on as the form's Components.
    var = {}                    # component name -> C++ variable
    fallback = handlers.get("NotPorted") == "notported"

    def bind(p, prop, handler, kind):
        """Connects event 'prop' of component variable 'p' to 'handler' if the
        class declares it with the 'kind' signature (else to NotPorted, for a
        notify event, when the class has it)."""
        if handlers.get(handler) == kind:
            if kind == "notify":
                events.append(f"        {p}->{prop} = [form](TObject* s) {{ form->{handler}(s); }};")
            else:
                _, params, args = SPECIAL_EVENTS[prop]
                events.append(f"        {p}->{prop} = [form]({params}) {{ form->{handler}({args}); }};")
        elif fallback and kind == "notify":
            events.append(f"        {p}->{prop} = [form](TObject*) {{ form->NotPorted({cstr(handler)}); }};")

    def walk(o, parent):
        """Emits the creation and properties of 'o' (if declared) and its children."""
        declared = members.get(o.name)
        cls_name = declared or (o.cls if o.cls in CATEGORY else None)
        if cls_name:
            cat = CATEGORY.get(cls_name)
            if cat is None:
                problems.append(f"{o.name}: unsupported component type {cls_name}")
                return
            p = f"c_{o.name}"
            var[o.name] = p
            w(f"        {cls_name}* {p} = new {cls_name}(form);")
            if declared:
                w(f"        form->{o.name} = {p};")
            w(f"        {p}->Name = {cstr(o.name)};")
            if parent is not None and cat not in ("component", "dialog", "timer", "comport", "socket"):
                w(f"        {p}->Parent = {parent};")
            allowed = PROPS[cat]
            items = o.props.get("Items.Strings")
            if cat == "bevel":
                for bp in ("Shape", "Style"):
                    bv = o.props.get(bp)
                    if bv and bv[0] == "ident" and bv[1].startswith("bs"):
                        w(f"        {p}->{bp} = {bv[1]};")
            panels = o.props.get("Panels")
            if o.cls == "TStatusBar" and panels and panels[0] == "collection" and panels[1]:
                for i, item in enumerate(panels[1]):
                    if "Width" in item and item["Width"][0] == "int":
                        w(f"        {p}->Panels->Items[{i}]->Width = {item['Width'][1]};")
                    if "Text" in item and item["Text"][0] == "str":
                        w(f"        {p}->Panels->Items[{i}]->Text = {cvalue(item['Text'])};")
            if cat == "toolbutton":
                st = o.props.get("Style")
                if st and st[0] == "ident" and st[1].startswith("tbs"):
                    w(f"        {p}->Style = {st[1]};")
            if cat == "listview":
                cols = o.props.get("Columns")
                if cols and cols[0] == "collection":
                    for item in cols[1]:
                        w(f"        {{ TListColumn* col = {p}->Columns->Add();")
                        if "Caption" in item and item["Caption"][0] == "str":
                            w(f"          col->Caption = {cvalue(item['Caption'])};")
                        if "Width" in item and item["Width"][0] == "int":
                            w(f"          col->Width = {item['Width'][1]}; }}")
                        else:
                            w("        }")
            al = o.props.get("Align")
            if al and al[0] == "ident" and al[1] in ("alNone", "alTop", "alBottom", "alLeft", "alRight", "alClient") \
                    and cat not in ("menuitem", "component", "dialog", "timer"):
                w(f"        {p}->Align = {al[1]};")
            if cat == "updown":
                ov = o.props.get("Orientation")
                if ov and ov[0] == "ident" and ov[1].startswith("ud"):
                    w(f"        {p}->Orientation = {ov[1]};")
            if cat == "comport":
                for cp, target in (("BaudRate", "BaudRate"), ("StopBits", "StopBits"),
                                   ("DataBits", "DataBits"), ("Parity.Bits", "Parity->Bits")):
                    cv = o.props.get(cp)
                    if cv and cv[0] == "ident":
                        w(f"        {p}->{target} = {cv[1]};")
            if cat == "memo":
                lines = o.props.get("Lines.Strings")
                if lines:
                    for it in lines[1]:
                        w(f"        {p}->Lines->Add({cvalue(it)});")
                sb = o.props.get("ScrollBars")
                if sb and sb[0] == "ident" and sb[1].startswith("ss"):
                    w(f"        {p}->ScrollBars = {sb[1]};")
            if cat == "shape":
                sh = o.props.get("Shape")
                if sh and sh[0] == "ident" and sh[1].startswith("st"):
                    w(f"        {p}->Shape = {sh[1]};")
                for sp, target in (("Brush.Color", "Brush->Color"), ("Pen.Color", "Pen->Color")):
                    sv = o.props.get(sp)
                    if sv and (sv[0] == "int" or (sv[0] == "ident" and sv[1].startswith("cl"))):
                        w(f"        {p}->{target} = {sv[1]};")
            fn = o.props.get("Font.Name")
            if fn and fn[0] == "str" and o.props.get("ParentFont", ("bool", True))[1] is False:
                w(f"        {p}->Font->Name = {cvalue(fn)};")
            if cat == "listbox" and items:
                for it in items[1]:
                    w(f"        {p}->Items->Add({cvalue(it)});")
            if cat == "label":
                al = o.props.get("Alignment")
                if al and al[0] == "ident" and al[1] in ("taRightJustify", "taCenter"):
                    w(f"        {p}->Alignment = {al[1]};")
            if cat == "combobox":
                style = o.props.get("Style")
                if style and style[0] == "ident":
                    w(f"        {p}->Style = {style[1]};")
                if items:
                    for it in items[1]:
                        w(f"        {p}->Items->Add({cvalue(it)});")
            if cat in ("speedbutton", "toolbutton"):
                for gp in GLYPH_PROPS:
                    g = o.props.get(gp)
                    if g and g[0] == "binary" and len(g[1]) > 8:
                        data = bytes.fromhex(g[1])[4:]     # Delphi: 4-byte size, then the .bmp
                        name = f"glyph_{o.name}"
                        glyphs.append(f"static const unsigned char {name}[{len(data)}] = {{" +
                                      ",".join(str(b) for b in data) + "};")
                        w(f"        {p}->Glyph->SetData({name}, sizeof({name}));")
                        break
            if cat == "image":
                pic = o.props.get("Picture.Data")
                if pic and pic[0] == "binary" and len(pic[1]) > 8:
                    raw = bytes.fromhex(pic[1])
                    kind = raw[1:1 + raw[0]].decode("latin-1")     # graphic class name
                    if kind == "TBitmap":
                        data = raw[1 + raw[0] + 4:]               # 4-byte size, then the .bmp
                        name = f"picture_{o.name}"
                        glyphs.append(f"static const unsigned char {name}[{len(data)}] = {{" +
                                      ",".join(str(b) for b in data) + "};")
                        w(f"        {p}->Picture->Bitmap->SetData({name}, sizeof({name}));")
            # fonts and colours of controls (the form's font is the default)
            fs = o.props.get("Font.Style")
            if fs and fs[0] == "set" and fs[1]:
                w(f"        {p}->Font->Style = {' | '.join(fs[1])};")
            for fp in ("Font.Color", "Color"):
                fc = o.props.get(fp)
                if fc and fc[0] in ("ident", "int") and (fc[0] == "int" or fc[1].startswith("cl")):
                    target = "Font->Color" if fp == "Font.Color" else "Color"
                    w(f"        {p}->{target} = {fc[1]};")
            fh = o.props.get("Font.Height")
            if fh and fh[0] == "int":
                w(f"        {p}->Font->Height = {fh[1]};")
            if cat == "grid" and "FixedRows" in o.props:
                w(f"        {p}->TopRow = {o.props['FixedRows'][1]};  // VCL: TopRow starts at FixedRows")
            if cat == "grid":
                cw = o.props.get("ColWidths")
                if cw and cw[0] == "list":
                    for i, v in enumerate(cw[1]):
                        if v[0] == "int":
                            w(f"        {p}->ColWidths[{i}] = {v[1]};")
            for prop, v in o.props.items():
                if prop in ("Style", "Items.Strings") and cat in ("combobox", "listbox"):
                    continue
                if prop in SPECIAL_EVENTS:
                    bind(p, prop, v[1], SPECIAL_EVENTS[prop][0])
                    continue
                if prop == "OnError" and handlers.get(v[1]) == "comerror":
                    events.append(f"        {p}->OnError = [form](TObject* s, TComErrors e) {{ form->{v[1]}(s, e); }};")
                    continue
                if prop == "OnClick" and cat == "updown":
                    if handlers.get(v[1]) == "udclick":
                        events.append(f"        {p}->OnClick = [form](TObject* s, TUDBtnType b) {{ form->{v[1]}(s, b); }};")
                    continue
                if prop in NOTIFY_EVENTS:
                    bind(p, prop, v[1], "notify")
                    continue
                if prop in ("PopupMenu", "ActivePage"):
                    deferred.append((p, prop, v[1]))
                    continue
                if prop not in allowed:
                    continue
                if prop == "Anchors" and v[0] == "set":
                    bits = [{"akLeft": "akLeft", "akTop": "akTop", "akRight": "akRight",
                             "akBottom": "akBottom"}[a] for a in v[1]]
                    w(f"        {p}->Anchors = {' | '.join(bits) if bits else '0'};")
                    continue
                if prop == "State":
                    if v[1] in ("cbChecked", "cbGrayed"):
                        w(f"        {p}->Checked.SetSilently(true);")
                    continue
                if prop == "Checked" and cat == "checkbox":
                    w(f"        {p}->Checked.SetSilently({cvalue(v)});")
                    continue
                if prop == "Text" and cat == "edit":
                    w(f"        {p}->SetTextSilently({cvalue(v)});")
                    continue
                if v[0] in ("str", "int", "bool"):
                    w(f"        {p}->{prop} = {cvalue(v)};")
            parent = p if cat not in ("component", "dialog", "timer", "comport", "socket") else parent
        for c in o.children:
            walk(c, parent)

    created = set()
    def collect(o):
        """Every component name in the tree, into 'created'."""
        created.add(o.name)
        for c in o.children:
            collect(c)
    collect(root)
    for name in members:
        if name not in created and name in PUBLISHED:
            problems.append(f"{name}: declared in the class but not in the .dfm")

    for c in root.children:
        walk(c, "form")
    if problems:
        raise SystemExit("dfm2cpp: " + "; ".join(problems))
    for p, prop, target in deferred:
        if target in var:
            out.append(f"        {p}->{prop} = {var[target]};")
        elif "." in target and prop == "PopupMenu":
            # another form's menu ("Dbg.MemDumpPopup"): that form exists
            # by now (created earlier, as the VCL requires)
            out.append(f"        {p}->{prop} = FindFormComponent({cstr(target)});")
    out.extend(events)
    w("}")
    # glyph data must precede the function that uses it
    if glyphs:
        start = out.index(f"void InitialiseComponents({cls}* form)")
        out[start:start] = glyphs + [""]
    w("")
    w(f"void FormCreated({cls}* form)")
    w("{")
    oc = root.props.get("OnCreate")
    if oc and handlers.get(oc[1]) == "notify":
        w(f"        form->{oc[1]}(form);")
    else:
        w("        (void)form;")
    w("}")
    return "\n".join(out) + "\n"


def main():
    """Command line: see the module docstring (--dump prints the parsed tree)."""
    ap = argparse.ArgumentParser()
    ap.add_argument("--dfm", required=True)
    ap.add_argument("--header", required=True)
    ap.add_argument("--class", dest="cls", required=True)
    ap.add_argument("--include", action="append", default=[])
    ap.add_argument("--out", required=True)
    ap.add_argument("--out-header", help="also write a header declaring the functions")
    ap.add_argument("--dump", action="store_true", help="print the parsed form tree")
    a = ap.parse_args()

    root = load_dfm(a.dfm)
    if a.dump:
        def show(o, d=0):
            """Prints 'o' and its children, indented by depth 'd'."""
            print("  " * d + f"{o.name}: {o.cls}")
            for k, v in o.props.items():
                if v[0] != "binary":
                    print("  " * d + f"  {k} = {v}")
            for c in o.children:
                show(c, d + 1)
        show(root)
        return
    members, handlers = parse_header(a.header, a.cls)
    # Absolute include paths are written relative to the generated file, so
    # the generated code holds no absolute paths.
    out_dir = os.path.dirname(os.path.abspath(a.out))
    a.include = [os.path.relpath(i, out_dir) if os.path.isabs(i) else i for i in a.include]
    code = emit(root, members, handlers, a.cls, a.include)
    with open(a.out, "w", encoding="latin-1") as f:
        f.write(code)
    if a.out_header:
        guard = "EO_DFM_" + re.sub(r"\W", "_", a.cls).upper() + "_H"
        incs = "".join(f'#include "{i}"\n' for i in a.include)
        with open(a.out_header, "w", encoding="latin-1") as f:
            f.write(f"/* Generated by tools/dfm2cpp.py - do not edit. */\n"
                    f"#ifndef {guard}\n#define {guard}\n{incs}"
                    f"void InitialiseComponents({a.cls}* form);\n"
                    f"void FormCreated({a.cls}* form);\n#endif\n")


if __name__ == "__main__":
    main()
