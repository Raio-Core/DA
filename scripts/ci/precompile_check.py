#!/usr/bin/env python3
"""Fast pre-build check for DarkAge C++ (runs in CI without Unreal).

Catches the compile errors that have cost full local Unreal builds:

  C4456/C4457  a local hides another local or a parameter
  C4458        a local or parameter hides a data member of its class, including
               members inherited from engine classes (UWidget::Slot, AActor::Owner)
  C4459        a local or parameter hides a namespace-scope variable, including
               names leaked into later files of the same unity build by a
               file-scope `using namespace` or an anonymous namespace
  C2065/C2872  the flags argument of IMPLEMENT_SIMPLE_AUTOMATION_TEST is not
               visible at file scope, is ambiguous, or is only visible because an
               earlier file in the unity build pulls it in
  WINMACRO     a name that windows.h defines as a macro (FormatMessage, ReplaceFile)
  DATA         a preset recipe without a crafting station or without exactly one skill

Unity builds are modelled the way UnrealBuildTool builds them: every .cpp file
of a module is read in path order as one translation unit. (UBT splits large
modules into several unity files, so this is slightly stricter than one build;
that is on purpose, because the split moves as files are added.)

Usage: precompile_check.py [--repo DIR] [--only-module NAME]...
Exit code 1 when any error is found. Output lines are file:line: CODE message,
plus GitHub Actions annotations when GITHUB_ACTIONS is set.
"""
import argparse
import os
import re
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ue_known_members import UE_MEMBERS, UE_BASES  # noqa: E402

try:
    import tree_sitter_cpp
    from tree_sitter import Language, Parser
except ImportError:  # pragma: no cover
    sys.exit('precompile_check needs tree-sitter: python3 -m pip install -r scripts/ci/requirements.txt')

LANG = Language(tree_sitter_cpp.language())
PARSER = Parser(LANG)

# Windows API names that windows.h defines as macros (Name -> NameW) and that
# Unreal does not #undef again. A DarkAge function or variable with one of
# these names is renamed in some files and not in others, which fails to link
# or to compile (FormatMessage, ReplaceFile). Names Unreal undefines itself
# (GetObject, SendMessage, DrawText, DeleteFile...) are safe and not listed.
WINDOWS_MACROS = set('''
FormatMessage ReplaceFile CreateFile CopyFileEx MoveFileEx RemoveDirectory SetFileAttributes
FindFirstFile FindNextFile GetTempPath GetModuleFileName GetModuleHandle LoadLibrary GetFullPathName
GetCurrentDirectory SetCurrentDirectory GetComputerName GetUserName CreateProcess CreateEvent OpenEvent
CreateMutex OpenMutex CreateSemaphore OpenSemaphore CreateWaitableTimer CreateFileMapping OpenFileMapping
SetEnvironmentVariable ExpandEnvironmentStrings OutputDebugString GetStartupInfo GetVersionEx LoadImage
LoadIcon LoadCursor LoadBitmap LoadMenu MessageBox CreateWindow CreateWindowEx RegisterClass
RegisterClassEx UnregisterClass DefWindowProc CallWindowProc GetWindowText SetWindowText GetWindowLong
SetWindowLong GetWindowLongPtr SetWindowLongPtr PeekMessage DispatchMessage RegisterWindowMessage
TextOut CreateFontIndirect EnumFonts GetTextMetrics GetTextExtentPoint32 CreateDC StartDoc RemoveProp
EnumProps CharUpper CharLower CharNext IsCharAlpha ShellExecute RegOpenKey RegOpenKeyEx RegQueryValue
RegQueryValueEx RegSetValue RegSetValueEx RegCreateKey RegCreateKeyEx RegDeleteKey RegDeleteValue
RegEnumKey RegEnumValue GetPrivateProfileString WritePrivateProfileString GetProfileString
RegisterEventSource OpenEventLog CreateService OpenService StartService GetDriveType GetDiskFreeSpace
GetDiskFreeSpaceEx GetVolumeInformation GetShortPathName GetLongPathName SearchPath GetSystemDirectory
GetWindowsDirectory CreateHardLink CreateSymbolicLink EncryptFile DecryptFile LookupAccountName
LookupPrivilegeValue LogonUser OpenDesktop EnumDisplaySettings EnumDisplayDevices ChangeDisplaySettings
GetKeyNameText MapVirtualKey VkKeyScan LoadAccelerators TranslateAccelerator AppendMenu InsertMenu
ModifyMenu GetMenuString CreateDialog DialogBox GetDlgItemText SetDlgItemText SendDlgItemMessage
GetTimeFormat GetDateFormat GetNumberFormat GetCurrencyFormat GetLocaleInfo SetLocaleInfo CompareString
LCMapString FoldString GetAtomName AddAtom FindAtom GlobalAddAtom GlobalFindAtom GetEnvironmentStrings
FreeEnvironmentStrings SetDllDirectory GetDllDirectory AddFontResource RemoveFontResource CreateMetaFile
GetEnhMetaFile ResetDC DeviceCapabilities CreateIC GetMonitorInfo EnumResourceNames FindResource
FindResourceEx BeginUpdateResource EndUpdateResource GetFileVersionInfo VerQueryValue GetObjectA
'''.split())

UNREAL_ALLOWED_FLAG_NAMES = re.compile(r'^EAutomationTestFlags')

# Unreal macros that the parser cannot read. They are blanked before parsing
# (keeping line numbers) or turned into the declaration they expand to.
MACRO_CALL = re.compile(
    r'\b(UCLASS|USTRUCT|UENUM|UINTERFACE|UPROPERTY|UFUNCTION|UPARAM|UMETA|UDELEGATE|GENERATED_BODY|'
    r'GENERATED_UCLASS_BODY|GENERATED_USTRUCT_BODY|GENERATED_IINTERFACE_BODY|GENERATED_UINTERFACE_BODY|'
    r'UE_DEPRECATED|UE_DEPRECATED_FORGAME|DECLARE_\w+|DEFINE_LOG_CATEGORY\w*|DEFINE_ATTRIBUTE_CAPTUREDEF|'
    r'IMPLEMENT_MODULE|IMPLEMENT_PRIMARY_GAME_MODULE|IMPLEMENT_GAME_MODULE|\w*ATTRIBUTE_ACCESSORS|'
    r'UE_INLINE_GENERATED_CPP_BY_NAME|RETURN_QUICK_DECLARE_CYCLE_STAT|PURE_VIRTUAL|'
    r'IMPLEMENT_\w*AUTOMATION_TEST|UE_DEFINE_GAMEPLAY_TAG\w*|UE_DECLARE_GAMEPLAY_TAG\w*)\s*\(')
TOKEN_BLANKS = re.compile(r'\b(?:[A-Z][A-Z0-9_]*_API|FORCENOINLINE|PRAGMA_\w+|UE_NODISCARD|ABSTRACT)\b')

SCOPE_NODES = {'compound_statement', 'for_statement', 'for_range_loop', 'if_statement', 'while_statement',
               'switch_statement', 'catch_clause', 'do_statement'}


def blank(text):
    return re.sub(r'[^\n]', ' ', text)


def strip_comments_and_strings(src):
    """Blank comments and string/char literals, keeping offsets and newlines."""
    out = []
    i, n = 0, len(src)
    while i < n:
        c = src[i]
        if src.startswith('//', i):
            j = src.find('\n', i)
            j = n if j < 0 else j
            out.append(' ' * (j - i)); i = j
        elif src.startswith('/*', i):
            j = src.find('*/', i + 2)
            j = n if j < 0 else j + 2
            out.append(blank(src[i:j])); i = j
        elif c == 'R' and src.startswith('R"', i):
            m = re.match(r'R"([^(\s]*)\(', src[i:])
            if m:
                end = src.find(')' + m.group(1) + '"', i)
                end = n if end < 0 else end + len(m.group(1)) + 2
                out.append('""' + blank(src[i + 2:end])[2:] if end - i >= 2 else src[i:end]); i = end
            else:
                out.append(c); i += 1
        elif c in '"\'':
            j = i + 1
            while j < n and src[j] != c and src[j] != '\n':
                j += 2 if src[j] == '\\' else 1
            j = min(j + 1, n)
            out.append(c + ' ' * max(0, j - i - 2) + (c if j - i >= 2 else '')); i = j
        else:
            out.append(c); i += 1
    return ''.join(out)


def matching_paren(s, open_idx):
    depth = 0
    for k in range(open_idx, len(s)):
        if s[k] == '(':
            depth += 1
        elif s[k] == ')':
            depth -= 1
            if depth == 0:
                return k
    return len(s) - 1


def resolve_preprocessor(s):
    """Keep the first branch of each #if chain (the second for '#if 0'), blank directives."""
    lines = s.split('\n')
    out = []
    stack = []  # each: [keeping_now, taken_any, parent_keeping]
    keeping = True
    i = 0
    while i < len(lines):
        line = lines[i]
        stripped = line.lstrip()
        if stripped.startswith('#'):
            # Join continuation lines of the directive.
            group = [line]
            while group[-1].rstrip().endswith('\\') and i + 1 < len(lines):
                i += 1; group.append(lines[i])
            directive = ' '.join(g.rstrip('\\') for g in group).lstrip()[1:].strip()
            word = re.match(r'(\w*)', directive).group(1)
            if word in ('if', 'ifdef', 'ifndef'):
                cond = directive[len(word):].strip()
                take = not (word == 'if' and cond in ('0', 'false'))
                stack.append([take and keeping, take, keeping])
                keeping = take and keeping
            elif word in ('elif', 'else') and stack:
                top = stack[-1]
                take = not top[1]
                if word == 'elif' and take:
                    take = directive[4:].strip() not in ('0', 'false')
                top[0] = take and top[2]
                top[1] = top[1] or take
                keeping = top[0]
            elif word == 'endif' and stack:
                keeping = stack.pop()[2]
            out.extend([''] * len(group))
        else:
            out.append(line if keeping else '')
        i += 1
    return '\n'.join(out)


class SourceFile:
    def __init__(self, repo, rel):
        self.rel = rel
        with open(os.path.join(repo, rel), encoding='utf-8', errors='replace') as f:
            self.raw = f.read()
        self.tests = []  # (line, test class, flags text)
        self.test_classes = []
        self.text = self._prepare()
        self.tree = PARSER.parse(self.text.encode('utf-8'))

    def _prepare(self):
        s = resolve_preprocessor(strip_comments_and_strings(self.raw))
        out = []
        pos = 0
        for m in MACRO_CALL.finditer(s):
            if m.start() < pos:
                continue
            name = m.group(1)
            close = matching_paren(s, m.end() - 1)
            args_text = s[m.end():close]
            line = s.count('\n', 0, m.start()) + 1
            seg = s[m.start():close + 1]
            if name.startswith(('UE_DEFINE_GAMEPLAY_TAG', 'UE_DECLARE_GAMEPLAY_TAG')):
                tag = args_text.split(',')[0].strip()
                repl = 'FNativeGameplayTag ' + tag
                repl = repl + blank(seg)[len(repl):] if len(repl) < len(seg) else repl
                repl += '\n' * (seg.count('\n') - repl.count('\n'))
            elif name.startswith('IMPLEMENT_') and name.endswith('AUTOMATION_TEST'):
                args = split_args(args_text)
                if args:
                    self.test_classes.append(args[0].strip())
                    self.tests.append((line, args[0].strip(), args[-1].strip()))
                repl = blank(seg)
            elif name == 'PURE_VIRTUAL':
                repl = '{}' + blank(seg)[2:]
            else:
                repl = blank(seg)
            out.append(s[pos:m.start()]); out.append(repl); pos = close + 1
        out.append(s[pos:])
        s = ''.join(out)
        s = TOKEN_BLANKS.sub(lambda m: ' ' * len(m.group(0)), s)
        s = re.sub(r'\bFORCEINLINE\b', 'inline     ', s)
        return s

    @staticmethod
    def _strip_comments_only(src):
        src = re.sub(r'/\*.*?\*/', lambda m: blank(m.group(0)), src, flags=re.S)
        return re.sub(r'//[^\n]*', lambda m: ' ' * len(m.group(0)), src)

    def node_text(self, node):
        return node.text.decode('utf-8', errors='replace')


def split_args(text):
    args, depth, cur = [], 0, ''
    for ch in text:
        if ch in '(<[{':
            depth += 1
        elif ch in ')>]}':
            depth -= 1
        if ch == ',' and depth == 0:
            args.append(cur); cur = ''
        else:
            cur += ch
    args.append(cur)
    return args


def line_of(node):
    return node.start_point[0] + 1


def declarator_name(node):
    """Innermost declared name of a declarator node, or None."""
    while node is not None:
        t = node.type
        if t in ('identifier', 'field_identifier'):
            return node.text.decode()
        if t in ('init_declarator', 'pointer_declarator', 'reference_declarator', 'array_declarator',
                 'parenthesized_declarator', 'attributed_declarator'):
            nxt = node.child_by_field_name('declarator')
            if nxt is None:
                nxt = next((c for c in node.named_children if c.type.endswith('declarator') or c.type in ('identifier', 'field_identifier')), None)
            node = nxt
            continue
        if t == 'function_declarator':
            return None
        if t == 'bitfield_clause':
            return None
        return None
    return None


def is_function_declarator(node):
    while node is not None:
        if node.type == 'function_declarator':
            return True
        if node.type in ('init_declarator', 'pointer_declarator', 'reference_declarator', 'parenthesized_declarator', 'attributed_declarator'):
            node = node.child_by_field_name('declarator')
            continue
        return False
    return False


def structured_names(node):
    """Identifiers of a structured binding anywhere under a declarator (auto& [A, B])."""
    while node is not None and node.type in ('reference_declarator', 'pointer_declarator', 'init_declarator'):
        nxt = next((c for c in node.named_children if c.type.endswith('declarator')), None)
        node = nxt
    if node is not None and node.type == 'structured_binding_declarator':
        return [(i.text.decode(), i) for i in node.named_children if i.type == 'identifier']
    return None


def declaration_names(decl):
    """(name, node) for each variable a declaration or field_declaration introduces."""
    names = []
    for c in decl.children_by_field_name('declarator'):
        sb = structured_names(c)
        if sb is not None:
            names.extend(sb)
            continue
        if is_function_declarator(c):
            continue
        n = declarator_name(c)
        if n:
            names.append((n, c))
    return names


def strip_template(name):
    return re.sub(r'<.*>$', '', name).strip()


class ClassInfo:
    def __init__(self, name, rel, fields, bases, static_methods=()):
        self.name, self.rel, self.fields, self.bases = name, rel, fields, bases
        self.static_methods = set(static_methods)


def is_static(node):
    return any(c.type == 'storage_class_specifier' and c.text.decode() == 'static' for c in node.children)


def function_name(declarator):
    d = declarator
    while d is not None and d.type != 'function_declarator':
        d = d.child_by_field_name('declarator')
    if d is None:
        return None
    n = d.child_by_field_name('declarator')
    return n.text.decode().split('::')[-1] if n is not None else None


class Checker:
    def __init__(self, repo):
        self.repo = repo
        self.errors = []
        self.classes = {}  # name -> [ClassInfo]
        self.header_ns_vars = {}  # ns -> {name: origin}
        self.header_usings = {}
        self.files = {}

    # ---------- reporting ----------
    def error(self, rel, line, code, msg):
        self.errors.append((rel, line, code, msg))

    # ---------- collection ----------
    def load(self, rels):
        for rel in rels:
            self.files[rel] = SourceFile(self.repo, rel)
        for sf in self.files.values():
            self._collect_classes(sf, sf.tree.root_node)
            for t in sf.test_classes:
                self.classes.setdefault(t, []).append(ClassInfo(t, sf.rel, set(), ['FAutomationTestBase']))
            if sf.rel.endswith('.h'):
                self._collect_namespace_scope(sf, sf.tree.root_node, '', self.header_ns_vars, self.header_usings)

    def _collect_classes(self, sf, node):
        for c in node.named_children:
            if c.type in ('class_specifier', 'struct_specifier') and c.child_by_field_name('body') is not None:
                name_node = c.child_by_field_name('name')
                if name_node is not None:
                    name = strip_template(name_node.text.decode().split('::')[-1])
                    fields, bases, statics = set(), [], set()
                    for b in c.named_children:
                        if b.type == 'base_class_clause':
                            for bt in b.named_children:
                                if bt.type in ('type_identifier', 'qualified_identifier', 'template_type'):
                                    bases.append(strip_template(bt.text.decode().split('::')[-1]))
                    body = c.child_by_field_name('body')
                    for f in body.named_children:
                        if f.type in ('field_declaration', 'declaration', 'function_definition'):
                            if f.type != 'function_definition':
                                for n in declaration_names(f):
                                    fields.add(n[0])
                            if is_static(f):
                                for d in f.children_by_field_name('declarator'):
                                    fn = function_name(d)
                                    if fn:
                                        statics.add(fn)
                    self.classes.setdefault(name, []).append(ClassInfo(name, sf.rel, fields, bases, statics))
                    self._collect_classes(sf, body)
                continue
            if c.type in ('function_definition', 'lambda_expression'):
                continue
            self._collect_classes(sf, c)

    def _collect_namespace_scope(self, sf, node, ns, table, usings):
        for c in node.named_children:
            t = c.type
            if t == 'namespace_definition':
                name_node = c.child_by_field_name('name')
                sub = ns if name_node is None else join_ns(ns, name_node.text.decode())
                body = c.child_by_field_name('body')
                if body is not None:
                    self._collect_namespace_scope(sf, body, sub, table, usings)
            elif t == 'declaration':
                for name, _ in declaration_names(c):
                    table.setdefault(ns, {}).setdefault(name, (sf.rel, line_of(c), 'header'))
            elif t == 'using_declaration' and c.text.decode().split()[1:2] == ['namespace']:
                target = c.text.decode().split()[-1].rstrip(';').strip()
                usings.setdefault(ns, []).append((target, sf.rel, line_of(c)))
            elif t in ('linkage_specification', 'declaration_list', 'ERROR', 'template_declaration'):
                self._collect_namespace_scope(sf, c, ns, table, usings)

    # ---------- class members ----------
    def class_fields(self, name, rel_hint, seen=None):
        seen = seen or set()
        if name in seen:
            return set()
        seen.add(name)
        out = set()
        infos = self.classes.get(name, [])
        same_file = [i for i in infos if i.rel == rel_hint]
        if same_file:
            infos = same_file
        elif len(infos) > 1:
            hdr = [i for i in infos if i.rel.endswith('.h')]
            infos = hdr or infos
        bases = []
        for info in infos:
            out |= info.fields
            bases += info.bases
        if not infos and name in UE_MEMBERS:
            pass
        if name in UE_MEMBERS:
            out |= set(UE_MEMBERS[name].split())
        if not infos and name in UE_BASES:
            bases.append(UE_BASES[name])
        for b in bases:
            out |= self.class_fields(b, rel_hint, seen)
        return out

    # ---------- unity walk ----------
    def check_module(self, module, cpps):
        self.ns_vars = {k: dict(v) for k, v in self.header_ns_vars.items()}
        self.usings = {k: list(v) for k, v in self.header_usings.items()}
        for rel in cpps:
            sf = self.files[rel]
            self.cur = sf
            self.pending_tests = list(sf.tests)
            self.ns_ranges = []
            self._find_ns_ranges(sf.tree.root_node, '')
            self._walk_namespace_scope(sf.tree.root_node, '')
            self._flush_tests(10 ** 9)

    def _find_ns_ranges(self, node, ns):
        for c in node.named_children:
            if c.type == 'namespace_definition':
                name_node = c.child_by_field_name('name')
                sub = ns if name_node is None else join_ns(ns, name_node.text.decode())
                self.ns_ranges.append((c.start_point[0] + 1, c.end_point[0] + 1, sub))
                body = c.child_by_field_name('body')
                if body is not None:
                    self._find_ns_ranges(body, sub)
            elif c.type in ('linkage_specification', 'ERROR', 'declaration_list'):
                self._find_ns_ranges(c, ns)

    def _ns_at_line(self, line):
        best = ''
        for (a, b, ns) in self.ns_ranges:
            if a <= line <= b and len(ns) >= len(best):
                best = ns
        return best

    def _walk_namespace_scope(self, node, ns):
        for c in node.named_children:
            self._flush_tests(line_of(c))
            t = c.type
            if t == 'namespace_definition':
                name_node = c.child_by_field_name('name')
                anonymous = name_node is None
                sub = ns if anonymous else join_ns(ns, name_node.text.decode())
                body = c.child_by_field_name('body')
                if body is not None:
                    self.anon_depth = getattr(self, 'anon_depth', 0) + (1 if anonymous else 0)
                    self._walk_namespace_scope(body, sub)
                    self.anon_depth -= (1 if anonymous else 0)
            elif t == 'declaration':
                for name, _ in declaration_names(c):
                    kind = 'anonymous namespace' if getattr(self, 'anon_depth', 0) else 'file scope'
                    self.ns_vars.setdefault(ns, {}).setdefault(name, (self.cur.rel, line_of(c), kind))
                self._check_class_bodies(c, ns)
            elif t == 'using_declaration' and c.text.decode().split()[1:2] == ['namespace']:
                target = c.text.decode().split()[-1].rstrip(';').strip()
                self.usings.setdefault(ns, []).append((target, self.cur.rel, line_of(c)))
            elif t == 'function_definition':
                self._check_function(c, ns, None)
            elif t in ('class_specifier', 'struct_specifier'):
                self._check_class_bodies_node(c, ns)
            elif t == 'template_declaration':
                self._walk_namespace_scope(c, ns)
            elif t in ('linkage_specification', 'declaration_list', 'ERROR'):
                self._walk_namespace_scope(c, ns)
            else:
                self._check_class_bodies(c, ns)

    def _check_class_bodies(self, node, ns):
        for c in node.named_children:
            if c.type in ('class_specifier', 'struct_specifier'):
                self._check_class_bodies_node(c, ns)
            elif c.type not in ('function_definition', 'compound_statement', 'lambda_expression'):
                self._check_class_bodies(c, ns)

    def _check_class_bodies_node(self, cls, ns):
        body = cls.child_by_field_name('body')
        name_node = cls.child_by_field_name('name')
        if body is None or name_node is None:
            return
        cname = strip_template(name_node.text.decode().split('::')[-1])
        for f in body.named_children:
            if f.type == 'function_definition':
                self._check_function(f, ns, cname)
            elif f.type == 'template_declaration':
                for g in f.named_children:
                    if g.type == 'function_definition':
                        self._check_function(g, ns, cname)
            elif f.type in ('field_declaration', 'declaration'):
                self._check_class_bodies(f, ns)
            elif f.type in ('class_specifier', 'struct_specifier'):
                self._check_class_bodies_node(f, ns)

    # ---------- name lookup ----------
    def _resolve_ns(self, target, ns):
        parts = ns.split('::') if ns else []
        for k in range(len(parts), -1, -1):
            cand = join_ns('::'.join(parts[:k]), target)
            if cand in self.ns_vars or cand in self.usings:
                return cand
        return target

    def _namespaces_visible(self, chain, extra_usings=(), local_rel=None):
        """[(namespace, via)] whose variables are visible from a scope nested in chain.
        With local_rel, only using-directives from that file or from headers count."""
        out, seen = [], set()

        def add(ns, via, depth=0):
            if ns in seen or depth > 4:
                return
            seen.add(ns)
            out.append((ns, via))
            for (target, rel, line) in self.usings.get(ns, []):
                if local_rel is not None and rel != local_rel and not rel.endswith('.h'):
                    continue
                add(self._resolve_ns(target, ns), via or (rel, line, target), depth + 1)

        for ns in chain:
            add(ns, None)
        for (target, rel, line, ns) in extra_usings:
            add(self._resolve_ns(target, ns), (rel, line, target))
        return out

    def _lookup_var(self, name, chain, extra_usings=(), local_rel=None):
        hits = []
        for ns, via in self._namespaces_visible(chain, extra_usings, local_rel):
            origin = self.ns_vars.get(ns, {}).get(name)
            if origin and (local_rel is None or origin[0] == local_rel or origin[2] == 'header'):
                hits.append((ns, origin, via))
        return hits

    # ---------- automation test flags ----------
    def _flush_tests(self, before_line):
        while self.pending_tests and self.pending_tests[0][0] < before_line:
            line, test, flags = self.pending_tests.pop(0)
            self._check_test_flags(line, test, flags)

    def _check_test_flags(self, line, test, flags):
        ns = self._ns_at_line(line)
        chain = ns_chain(ns)
        rel = self.cur.rel
        for m in re.finditer(r'(?<![\w:])((?:\w+::)*)(\w+)\b(?!\s*::)', flags):
            qual, name = m.group(1), m.group(2)
            if UNREAL_ALLOWED_FLAG_NAMES.match(qual + name) or qual.startswith('EAutomationTestFlags') or name.isdigit():
                continue
            if qual:
                target = self._resolve_ns(qual[:-2], ns)
                if name not in self.ns_vars.get(target, {}):
                    self.error(rel, line, 'C2065', f"{test}: '{qual}{name}' is not declared before this test "
                               f"(nothing named {name} in namespace {qual[:-2]} so far)")
                continue
            hits = self._lookup_var(name, chain)
            spaces = sorted({h[0] for h in hits})
            if not hits:
                self.error(rel, line, 'C2065', f"{test}: '{name}' is not visible at file scope here. The test macro "
                           f"expands outside any function, so name it in full (for example MyTests::{name}) "
                           f"or declare it before the test")
            elif len(spaces) > 1:
                where = ', '.join(f"{s or 'global'} ({h[1][0]}:{h[1][1]})" for s in spaces for h in hits if h[0] == s)
                self.error(rel, line, 'C2872', f"{test}: '{name}' is ambiguous here, it is visible from {where}. "
                           f"Name it in full")
            else:
                ns_hit, origin, via = hits[0]
                if self._lookup_var(name, chain, local_rel=rel):
                    pass
                elif via is None and origin[2] != 'header' and origin[0] != rel:
                    self.error(rel, line, 'C2065', f"{test}: '{name}' is only visible because {origin[0]}:{origin[1]} "
                               f"declares it earlier in the same unity build. It fails when this file compiles on "
                               f"its own; declare it here or name it in full")
                elif via is not None and via[0] != rel and not via[0].endswith('.h'):
                    self.error(rel, line, 'C2065', f"{test}: '{name}' is only visible because {via[0]}:{via[1]} has "
                               f"'using namespace {via[2]}' earlier in the same unity build. It fails when this file "
                               f"compiles on its own; name it in full here")

    # ---------- function bodies ----------
    def _check_function(self, fn, ns, class_ctx):
        decl = fn.child_by_field_name('declarator')
        fdecl = decl
        while fdecl is not None and fdecl.type != 'function_declarator':
            fdecl = fdecl.child_by_field_name('declarator')
        if fdecl is None:
            return
        name_node = fdecl.child_by_field_name('declarator')
        qname = name_node.text.decode() if name_node is not None else '?'
        chain = ns_chain(ns)
        if '::' in qname:
            scopes = [strip_template(p) for p in qname.split('::')[:-1]]
            prefix = ns
            for i, sc in enumerate(scopes):
                if sc in self.classes and (i == len(scopes) - 1 or scopes[i + 1] not in self.classes):
                    class_ctx = sc
                    break
                prefix = join_ns(prefix, sc) if sc else prefix
                chain = ns_chain(self._resolve_ns(prefix, ns) if prefix != ns else ns)
        short = qname.split('::')[-1]
        static = is_static(fn) or any(short in i.static_methods for i in self.classes.get(class_ctx or '', []))
        # MSVC does not report C4458 inside static member functions (no object, so no member to hide).
        members = self.class_fields(class_ctx, self.cur.rel) if class_ctx and not static else set()
        fname = qname
        params = self._params(fdecl)
        param_scope = Scope(kind='param')
        for pname, pnode in params:
            self._check_new_name(pname, pnode, [], members, chain, class_ctx, fname, is_param=True)
            param_scope.names[pname] = line_of(pnode)
        body = fn.child_by_field_name('body')
        if body is None:
            return
        # Constructor initializer lists can hold lambdas; skip them.
        ctx = FunctionCtx(fname, class_ctx, members, chain)
        self._walk_body(body, [param_scope], ctx)

    def _params(self, fdecl):
        out = []
        plist = fdecl.child_by_field_name('parameters')
        if plist is None:
            return out
        for p in plist.named_children:
            if p.type in ('parameter_declaration', 'optional_parameter_declaration'):
                d = p.child_by_field_name('declarator')
                n = declarator_name(d) if d is not None else None
                if n:
                    out.append((n, d))
        return out

    def _check_new_name(self, name, node, scopes, members, chain, class_ctx, fname, is_param=False, extra_usings=()):
        rel = self.cur.rel
        line = line_of(node)
        for sc in reversed(scopes):
            if name in sc.names:
                if sc.kind == 'param':
                    self.error(rel, line, 'C4457', f"'{name}' hides a function parameter in {fname}")
                else:
                    self.error(rel, line, 'C4456', f"'{name}' hides the local declared at line {sc.names[name]} in {fname}")
                return
        what = 'parameter' if is_param else 'local'
        if name in members:
            self.error(rel, line, 'C4458', f"{what} '{name}' hides a member of {class_ctx} (or its base classes) in {fname}")
            return
        hits = self._lookup_var(name, chain, extra_usings)
        if hits:
            ns_hit, origin, via = hits[0]
            src = f"{origin[0]}:{origin[1]}"
            how = f" (pulled in by 'using namespace {via[2]}' at {via[0]}:{via[1]})" if via else ''
            label = ns_hit + '::' + name if ns_hit else name
            self.error(rel, line, 'C4459', f"{what} '{name}' hides {label} declared at {src}{how} in {fname}")

    def _walk_body(self, node, scopes, ctx):
        t = node.type
        if t == 'lambda_expression':
            sc = Scope(kind='lambda')
            caps = node.child_by_field_name('captures') or next((c for c in node.named_children if c.type == 'lambda_capture_specifier'), None)
            if caps is not None:
                for c in caps.named_children:
                    if c.type == 'lambda_capture_initializer':
                        n = c.child_by_field_name('left') or (c.named_children[0] if c.named_children else None)
                        if n is not None and n.type == 'identifier':
                            self._declare(n.text.decode(), n, scopes, ctx, sc)
            d = node.child_by_field_name('declarator')
            if d is not None:
                plist = d.child_by_field_name('parameters')
                if plist is not None:
                    for p in plist.named_children:
                        if p.type in ('parameter_declaration', 'optional_parameter_declaration'):
                            pd = p.child_by_field_name('declarator')
                            n = declarator_name(pd) if pd is not None else None
                            if n:
                                self._declare(n, pd, scopes, ctx, sc)
            body = node.child_by_field_name('body')
            if body is not None:
                self._walk_body(body, scopes + [sc], ctx)
            return
        if t in ('class_specifier', 'struct_specifier', 'function_definition', 'enum_specifier'):
            return
        if t in SCOPE_NODES:
            sc = Scope(kind='block')
            new_scopes = scopes + [sc]
            for c in node.named_children:
                self._walk_body(c, new_scopes, ctx)
            return
        if t == 'for_range_loop':
            return  # handled in SCOPE_NODES (kept for clarity)
        if t == 'declaration':
            for name, dnode in declaration_names(node):
                self._declare(name, dnode, scopes, ctx, scopes[-1])
            decls = node.children_by_field_name('declarator')
            for c in node.named_children:
                if c in decls:
                    if c.type == 'init_declarator':
                        val = c.child_by_field_name('value')
                        if val is not None:
                            self._walk_body(val, scopes, ctx)
                else:
                    self._walk_body(c, scopes, ctx)
            return
        if t == 'using_declaration' and node.text.decode().split()[1:2] == ['namespace']:
            target = node.text.decode().split()[-1].rstrip(';').strip()
            scopes[-1].usings.append((target, self.cur.rel, line_of(node), ctx.chain[0]))
            return
        if t == 'parameter_declaration' and node.parent is not None and node.parent.parent is not None \
                and node.parent.parent.type == 'catch_clause':
            d = node.child_by_field_name('declarator')
            n = declarator_name(d) if d is not None else None
            if n:
                self._declare(n, d, scopes, ctx, scopes[-1])
            return
        if node.parent is not None and node.parent.type == 'for_range_loop' and node == node.parent.child_by_field_name('declarator'):
            sb = structured_names(node)
            if sb is not None:
                for name, inode in sb:
                    self._declare(name, inode, scopes, ctx, scopes[-1])
            else:
                n = declarator_name(node)
                if n:
                    self._declare(n, node, scopes, ctx, scopes[-1])
            return
        for c in node.named_children:
            self._walk_body(c, scopes, ctx)

    def _declare(self, name, node, scopes, ctx, target):
        extra = [u for sc in scopes for u in sc.usings]
        self._check_new_name(name, node, scopes, ctx.members, ctx.chain, ctx.class_ctx, ctx.fname, extra_usings=extra)
        target.names.setdefault(name, line_of(node))

    # ---------- other checks ----------
    def check_windows_macros(self, rels):
        for rel in rels:
            sf = self.files[rel]
            for i, line in enumerate(sf.text.split('\n'), 1):
                for m in re.finditer(r'(?<![\w:])([A-Za-z_]\w*)\b', line):
                    if m.group(1) in WINDOWS_MACROS:
                        self.error(rel, i, 'WINMACRO', f"'{m.group(1)}' is a Windows macro (windows.h turns it into "
                                   f"{m.group(1)}W), so this name is spelled differently in some files. Rename it")


class Scope:
    def __init__(self, kind):
        self.kind = kind
        self.names = {}
        self.usings = []


class FunctionCtx:
    def __init__(self, fname, class_ctx, members, chain):
        self.fname, self.class_ctx, self.members, self.chain = fname, class_ctx, members, chain


def join_ns(a, b):
    b = b.strip().lstrip(':')
    return f'{a}::{b}' if a else b


def ns_chain(ns):
    parts = ns.split('::') if ns else []
    return ['::'.join(parts[:k]) for k in range(len(parts), -1, -1)]


# ---------- data rules ----------
def check_recipe_data(repo, errors):
    """Every preset recipe has a crafting station (or is listed as hand-made in the station test) and
    exactly one crafting skill. Mirrors DA.Gameplay.Loop.Crafting.StationRules and
    DA.Gameplay.Skills.Wiring.EveryPresetRecipeHasASkill."""
    presets = 'Source/DAGameplay/Private/Items/DAItemPresets.cpp'
    station = 'Source/DAGameplay/Private/Crafting/DACraftingStation.cpp'
    skills = 'Source/DAGameplay/Private/Skills/DASkillPresets.cpp'
    station_test = 'Source/DAGameplay/Private/Tests/DACraftingStationTests.cpp'
    exists = lambda p: os.path.exists(os.path.join(repo, p))
    if not exists(presets):
        return
    read = lambda p: SourceFile._strip_comments_only(open(os.path.join(repo, p), encoding='utf-8', errors='replace').read())
    src = read(presets)
    m = re.search(r'Recipes\s*\(\s*\)\s*\{', src)
    if not m:
        return
    body = src[m.end():src.find('return Specs', m.end())]
    recipes = []
    for rm in re.finditer(r'\{\s*TEXT\("(Recipe_\w+)"\)', body):
        recipes.append((rm.group(1), src.count('\n', 0, m.end() + rm.start()) + 1))
    st_src = read(station) if exists(station) else ''
    sm = re.search(r'GetPresetStation\s*\(\s*FName\s+\w+\s*\)\s*\{', st_src)
    stations = set()
    if sm:
        st_body = st_src[sm.end():st_src.find('for (', sm.end())]
        stations = set(re.findall(r'TEXT\("(Recipe_\w+)"\)', st_body))
    hand_made = set()
    if os.path.exists(os.path.join(repo, station_test)):
        hand_made = set(re.findall(r'RecipeId\s*==\s*FName\(TEXT\("(Recipe_\w+)"\)\)', read(station_test)))
    sk_src = read(skills) if exists(skills) else ''
    owners = {}
    for cm in re.finditer(r'Crafting\(\s*TEXT\("(Skill_\w+)"\)', sk_src):
        end = sk_src.find('}))', cm.end())
        for rid in re.findall(r'TEXT\("(Recipe_\w+)"\)', sk_src[cm.end():end]):
            owners.setdefault(rid, []).append(cm.group(1))
    for rid, line in recipes:
        if st_src and rid not in stations and rid not in hand_made:
            errors.append((presets, line, 'DATA', f"{rid} has no crafting station. Add it to "
                           f"FDACraftingRules::GetPresetStation in {station} (StationRules test)"))
        n = len(owners.get(rid, []))
        if sk_src and n != 1:
            got = ', '.join(owners.get(rid, [])) or 'none'
            errors.append((presets, line, 'DATA', f"{rid} must be trained by exactly one crafting skill, found {got}. "
                           f"See {skills} (EveryPresetRecipeHasASkill test)"))


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--repo', default=os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..')))
    ap.add_argument('--only-module', action='append', default=[])
    args = ap.parse_args()
    t0 = time.time()
    repo = os.path.abspath(args.repo)
    src_root = os.path.join(repo, 'Source')
    rels = []
    for root, _, fs in os.walk(src_root):
        for f in fs:
            if f.endswith(('.h', '.cpp')):
                rels.append(os.path.relpath(os.path.join(root, f), repo).replace(os.sep, '/'))
    rels.sort(key=str.lower)
    checker = Checker(repo)
    checker.load(rels)
    modules = {}
    for rel in rels:
        parts = rel.split('/')
        if len(parts) > 2 and rel.endswith('.cpp'):
            modules.setdefault(parts[1], []).append(rel)
    for mod, cpps in sorted(modules.items()):
        if args.only_module and mod not in args.only_module:
            continue
        checker.check_module(mod, sorted(cpps, key=str.lower))
    checker.check_windows_macros(rels)
    check_recipe_data(repo, checker.errors)

    seen = set()
    errs = []
    for e in checker.errors:
        if e not in seen:
            seen.add(e); errs.append(e)
    errs.sort()
    gh = os.environ.get('GITHUB_ACTIONS') == 'true'
    for rel, line, code, msg in errs:
        print(f'{rel}:{line}: {code} {msg}')
        if gh:
            print(f'::error file={rel},line={line},title={code}::{msg}')
    n_files = len(rels)
    print(f'\nprecompile_check: {len(errs)} error(s) in {n_files} files, {time.time() - t0:.1f}s', file=sys.stderr)
    return 1 if errs else 0


if __name__ == '__main__':
    sys.exit(main())
