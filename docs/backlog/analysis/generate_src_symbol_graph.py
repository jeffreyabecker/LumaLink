from __future__ import annotations

import json
import shlex
from pathlib import Path
from typing import Dict, Optional, Set

from clang import cindex

ROOT = Path(__file__).resolve().parents[3]
SRC_ROOT = (ROOT / "src").resolve()
COMPILE_COMMANDS = ROOT / ".out" / "build" / "windows-msvc-debug" / "compile_commands.json"
OUTPUT_PATH = ROOT / "docs" / "backlog" / "analysis" / "src-symbol-graph.json"
LIBCLANG = Path(r"C:\Program Files\LLVM\bin\libclang.dll")

SYMBOL_KINDS = {
    cindex.CursorKind.NAMESPACE,
    cindex.CursorKind.NAMESPACE_ALIAS,
    cindex.CursorKind.CLASS_DECL,
    cindex.CursorKind.STRUCT_DECL,
    cindex.CursorKind.UNION_DECL,
    cindex.CursorKind.CLASS_TEMPLATE,
    cindex.CursorKind.CLASS_TEMPLATE_PARTIAL_SPECIALIZATION,
    cindex.CursorKind.ENUM_DECL,
    cindex.CursorKind.ENUM_CONSTANT_DECL,
    cindex.CursorKind.TYPEDEF_DECL,
    cindex.CursorKind.TYPE_ALIAS_DECL,
    cindex.CursorKind.VAR_DECL,
    cindex.CursorKind.FIELD_DECL,
    cindex.CursorKind.FUNCTION_DECL,
    cindex.CursorKind.FUNCTION_TEMPLATE,
    cindex.CursorKind.CXX_METHOD,
    cindex.CursorKind.CONSTRUCTOR,
    cindex.CursorKind.DESTRUCTOR,
    cindex.CursorKind.CONVERSION_FUNCTION,
}

DEPENDENCY_KINDS = {
    cindex.CursorKind.TYPE_REF,
    cindex.CursorKind.TEMPLATE_REF,
    cindex.CursorKind.NAMESPACE_REF,
    cindex.CursorKind.MEMBER_REF_EXPR,
    cindex.CursorKind.DECL_REF_EXPR,
    cindex.CursorKind.CALL_EXPR,
    cindex.CursorKind.OVERLOADED_DECL_REF,
    cindex.CursorKind.CXX_BASE_SPECIFIER,
}

CPP_SUFFIXES = {".cpp", ".cc", ".cxx"}
HEADER_SUFFIXES = {".h", ".hpp", ".hh", ".hxx"}


MOVES = [
    {
        "symbol": "lumalink::ServiceRegistry",
        "file": "src/kernel/ServiceRegistry.h",
    },
    {
        "symbol": "lumalink::RenderingManager",
        "file": "src/render/control/RenderingManager.h",
    },
    {
        "symbol": "lumalink::OutputTypeDescriptor",
        "file": "src/render/outputs/OutputTypeDescriptor.h",
    },
    {
        "symbol": "lumalink::OutputDefinition",
        "file": "src/render/outputs/OutputDefinition.h",
    },
    {
        "symbol": "lumalink::OutputDefinitionInfo",
        "file": "src/render/outputs/OutputDefinition.h",
    },
    {
        "symbol": "lumalink::OutputDefinitionCodec",
        "file": "src/render/outputs/OutputDefinitionCodec.h",
    },
    {
        "symbol": "lumalink::IDescribeOutputTypes",
        "newSymbol": "lumalink::IOutputTypeCatalog",
        "file": "src/render/outputs/IOutputTypeCatalog.h",
    },
    {
        "symbol": "lumalink::OutputFactory",
        "newSymbol": "lumalink::OutputTypeRegistry",
        "file": "src/render/outputs/OutputTypeRegistry.h",
    },
    {
        "symbol": "lumalink::ICreateOutputBusses",
        "newSymbol": "lumalink::IOutputBusBuilder",
        "file": "src/render/outputs/IOutputBusBuilder.h",
    },
    {
        "symbol": "lumalink::render::EffectRegistration",
        "file": "src/render/effects/EffectRegistration.h",
    },
    {
        "symbol": "lumalink::render::EffectParameterDescriptor",
        "file": "src/render/effects/EffectParameterDescriptor.h",
    },
    {
        "symbol": "lumalink::render::EffectParameterOption",
        "file": "src/render/effects/EffectParameterDescriptor.h",
    },
    {
        "symbol": "lumalink::IFindEffectRegistrations",
        "newSymbol": "lumalink::IEffectRegistryView",
        "file": "src/render/effects/IEffectRegistryView.h",
    },
    {
        "symbol": "lumalink::DefaultEffectRegistrationProvider",
        "file": "src/render/effects/builtins/DefaultEffectRegistrationProvider.h",
    },
    {
        "symbol": "lumalink::ICreatePalettes",
        "newSymbol": "lumalink::IPaletteResolver",
        "file": "src/render/palettes/IPaletteResolver.h",
    },
    {
        "symbol": "lumalink::DefaultPaletteCreator",
        "file": "src/render/palettes/builtins/DefaultPaletteResolver.h",
    },
    {
        "symbol": "lumalink::PaletteCatalogStore",
        "newSymbol": "lumalink::PaletteLibraryStore",
        "file": "src/render/palettes/PaletteLibraryStore.h",
    },
    {
        "symbol": "lumalink::SceneManager",
        "newSymbol": "lumalink::SceneLibraryStore",
        "file": "src/scenes/SceneLibraryStore.h",
    },
    {
        "symbol": "lumalink::SceneApplicationService",
        "newSymbol": "lumalink::SceneApplier",
        "file": "src/scenes/SceneApplier.h",
    },
    {
        "symbol": "lumalink::PresetValueStore",
        "file": "src/presets/PresetValueStore.h",
    },
    {
        "symbol": "lumalink::RenderPipeline",
        "file": "src/render/pipeline/RenderPipeline.h",
    },
]


def is_under(path: Path, root: Path) -> bool:
    try:
        path.resolve().relative_to(root.resolve())
        return True
    except Exception:
        return False



def normalize_path(value: str, directory: Path) -> str:
    path = Path(value)
    if not path.is_absolute():
        path = (directory / path).resolve()
    return str(path)



def normalize_args(command: str, entry_file: Path, directory: Path) -> list[str]:
    args = shlex.split(command, posix=False)
    normalized: list[str] = []
    skip_next = False
    passthrough_path_flag: Optional[str] = None
    for arg in args[1:]:
        if skip_next:
            skip_next = False
            continue

        if passthrough_path_flag is not None:
            normalized.append(passthrough_path_flag)
            normalized.append(normalize_path(arg, directory))
            passthrough_path_flag = None
            continue

        if arg in {"-o", "/Fo"}:
            skip_next = True
            continue

        if arg == "-c":
            continue

        if arg in {"-isystem", "-include", "-imacros"}:
            passthrough_path_flag = arg
            continue

        if arg in {"-MD", "-MMD", "-MP", "-Winvalid-imported-macros", "-fmodules-ts"}:
            continue

        if arg in {"-MF", "-MT", "-MQ", "-x"}:
            skip_next = True
            continue

        if arg.startswith("-fmodule-mapper=") or arg.startswith("-fdeps-format="):
            continue

        if arg.startswith("-I") and len(arg) > 2:
            normalized.append("-I" + normalize_path(arg[2:], directory))
            continue

        if arg.startswith("-isystem") and len(arg) > len("-isystem"):
            normalized.append("-isystem")
            normalized.append(normalize_path(arg[len("-isystem"):], directory))
            continue

        arg_path = Path(arg)
        if arg_path.suffix.lower() in CPP_SUFFIXES and normalize_path(arg, directory) == str(entry_file):
            continue

        normalized.append(arg)

    return normalized



def location_path(cursor: cindex.Cursor) -> Optional[Path]:
    if cursor.location is None or cursor.location.file is None:
        return None
    return Path(str(cursor.location.file)).resolve()



def extent_lines(cursor: cindex.Cursor) -> tuple[int, int]:
    start = cursor.extent.start.line if cursor.extent.start else 0
    end = cursor.extent.end.line if cursor.extent.end else start
    return start, end



def semantic_chain(cursor: cindex.Cursor) -> list[str]:
    names: list[str] = []
    current = cursor.semantic_parent
    while current is not None and current.kind != cindex.CursorKind.TRANSLATION_UNIT:
        if current.spelling:
            names.append(current.spelling)
        current = current.semantic_parent
    names.reverse()
    return names



def qualified_name(cursor: cindex.Cursor) -> str:
    parts = semantic_chain(cursor)
    base = cursor.spelling or cursor.displayname or cursor.kind.name
    if cursor.kind in {
        cindex.CursorKind.FUNCTION_DECL,
        cindex.CursorKind.FUNCTION_TEMPLATE,
        cindex.CursorKind.CXX_METHOD,
        cindex.CursorKind.CONSTRUCTOR,
        cindex.CursorKind.DESTRUCTOR,
        cindex.CursorKind.CONVERSION_FUNCTION,
    }:
        base = cursor.displayname or base
    parts.append(base)
    return "::".join(part for part in parts if part)



def is_repo_symbol(cursor: cindex.Cursor) -> bool:
    symbol_file = location_path(cursor)
    return symbol_file is not None and is_under(symbol_file, SRC_ROOT)



def should_emit_symbol(cursor: cindex.Cursor) -> bool:
    if cursor.kind not in SYMBOL_KINDS:
        return False
    if not cursor.is_definition():
        return False
    if not is_repo_symbol(cursor):
        return False
    if cursor.kind == cindex.CursorKind.VAR_DECL:
        parent_kind = cursor.semantic_parent.kind if cursor.semantic_parent is not None else None
        if parent_kind not in {
            cindex.CursorKind.NAMESPACE,
            cindex.CursorKind.TRANSLATION_UNIT,
            cindex.CursorKind.CLASS_DECL,
            cindex.CursorKind.STRUCT_DECL,
            cindex.CursorKind.CLASS_TEMPLATE,
        }:
            return False
    return bool(cursor.spelling or cursor.displayname)



def symbol_identity(cursor: cindex.Cursor) -> str:
    usr = cursor.get_usr()
    if usr:
        return usr
    path = location_path(cursor)
    start, end = extent_lines(cursor)
    return f"{qualified_name(cursor)}@{path}:{start}:{end}"



def canonical_repo_cursor(cursor: Optional[cindex.Cursor]) -> Optional[cindex.Cursor]:
    if cursor is None:
        return None
    definition = cursor.get_definition()
    candidate = definition or cursor
    if not is_repo_symbol(candidate):
        return None
    return candidate



def collect_dependencies(cursor: cindex.Cursor, owner_id: str, seen: Set[str], symbol_ids: Set[str]) -> Set[str]:
    dependencies: Set[str] = set()
    for child in cursor.get_children():
        referenced = None
        if child.kind in DEPENDENCY_KINDS:
            referenced = getattr(child, "referenced", None)
            if referenced is None and child.kind == cindex.CursorKind.CXX_BASE_SPECIFIER:
                referenced = child.get_definition()
        if referenced is not None:
            target = canonical_repo_cursor(referenced)
            if target is not None:
                target_id = symbol_identity(target)
                if target_id != owner_id and target_id in symbol_ids:
                    dependencies.add(target_id)
        child_id = None
        if child.kind in SYMBOL_KINDS and child.is_definition() and is_repo_symbol(child):
            child_id = symbol_identity(child)
        if child_id is not None and child_id != owner_id:
            continue
        key = f"{child.hash}:{child.kind.value}:{child.location.line}:{child.location.column}"
        if key in seen:
            continue
        seen.add(key)
        dependencies.update(collect_dependencies(child, owner_id, seen, symbol_ids))
    return dependencies



def walk_symbols(cursor: cindex.Cursor, symbols: Dict[str, dict]) -> None:
    if should_emit_symbol(cursor):
        symbol_id = symbol_identity(cursor)
        path = location_path(cursor)
        start, end = extent_lines(cursor)
        existing = symbols.get(symbol_id)
        current = {
            "id": symbol_id,
            "symbol": qualified_name(cursor),
            "currentFile": {
                "filename": str(path.relative_to(ROOT)).replace('\\', '/'),
                "startLine": str(start),
                "endLine": str(end),
            },
            "dependsOn": set(),
        }
        if existing is None:
            symbols[symbol_id] = current
        else:
            existing["dependsOn"].update(current["dependsOn"])

    for child in cursor.get_children():
        child_path = location_path(child)
        if child_path is None:
            continue
        if not is_under(child_path, SRC_ROOT):
            continue
        walk_symbols(child, symbols)



def build_graph() -> dict:
    cindex.Config.set_library_file(str(LIBCLANG))
    compilation_db = json.loads(COMPILE_COMMANDS.read_text())
    src_entries_by_file: Dict[Path, tuple[Path, Path, str]] = {}
    for entry in compilation_db:
        file_path = Path(entry["file"])
        if not file_path.is_absolute():
            file_path = (Path(entry["directory"]) / file_path).resolve()
        else:
            file_path = file_path.resolve()
        if file_path.suffix.lower() not in CPP_SUFFIXES:
            continue
        if not is_under(file_path, SRC_ROOT):
            continue
        if not file_path.exists():
            continue
        src_entries_by_file.setdefault(file_path, (file_path, Path(entry["directory"]).resolve(), entry["command"]))

    src_entries = sorted(src_entries_by_file.values(), key=lambda item: str(item[0]))

    index = cindex.Index.create()
    symbols: Dict[str, dict] = {}
    parse_options = cindex.TranslationUnit.PARSE_INCOMPLETE | cindex.TranslationUnit.PARSE_SKIP_FUNCTION_BODIES
    skipped_files: list[dict[str, str]] = []
    header_args: Optional[list[str]] = None

    def try_parse(file_path: Path, directory: Path, command: str) -> Optional[cindex.TranslationUnit]:
        args = normalize_args(command, file_path, directory)
        try:
            return index.parse(str(file_path), args=args, options=parse_options)
        except cindex.TranslationUnitLoadError as exc:
            skipped_files.append(
                {
                    "filename": str(file_path.relative_to(ROOT)).replace('\\', '/'),
                    "reason": f"translation-unit-load-error: {exc}",
                }
            )
            return None

    for file_path, directory, command in src_entries:
        tu = try_parse(file_path, directory, command)
        if tu is None:
            continue
        if header_args is None:
            header_args = normalize_args(command, file_path, directory)
        walk_symbols(tu.cursor, symbols)

    symbol_ids = set(symbols.keys())

    for file_path, directory, command in src_entries:
        tu = try_parse(file_path, directory, command)
        if tu is None:
            continue
        stack: list[cindex.Cursor] = [tu.cursor]
        while stack:
            cursor = stack.pop()
            if should_emit_symbol(cursor):
                symbol_id = symbol_identity(cursor)
                seen: Set[str] = set()
                symbols[symbol_id]["dependsOn"].update(collect_dependencies(cursor, symbol_id, seen, symbol_ids))
                continue
            for child in cursor.get_children():
                child_path = location_path(child)
                if child_path is None or not is_under(child_path, SRC_ROOT):
                    continue
                stack.append(child)

    if header_args is not None:
        for header_path in sorted(SRC_ROOT.rglob("*")):
            if header_path.suffix.lower() not in HEADER_SUFFIXES:
                continue
            try:
                tu = index.parse(str(header_path), args=header_args + ["-xc++-header"], options=parse_options)
            except cindex.TranslationUnitLoadError:
                continue
            walk_symbols(tu.cursor, symbols)

        symbol_ids = set(symbols.keys())
        for header_path in sorted(SRC_ROOT.rglob("*")):
            if header_path.suffix.lower() not in HEADER_SUFFIXES:
                continue
            try:
                tu = index.parse(str(header_path), args=header_args + ["-xc++-header"], options=parse_options)
            except cindex.TranslationUnitLoadError:
                continue
            stack: list[cindex.Cursor] = [tu.cursor]
            while stack:
                cursor = stack.pop()
                if should_emit_symbol(cursor):
                    symbol_id = symbol_identity(cursor)
                    seen: Set[str] = set()
                    symbols[symbol_id]["dependsOn"].update(collect_dependencies(cursor, symbol_id, seen, symbol_ids))
                    continue
                for child in cursor.get_children():
                    child_path = location_path(child)
                    if child_path is None or not is_under(child_path, SRC_ROOT):
                        continue
                    stack.append(child)

    ordered_symbols = sorted(
        (
            {
                "symbol": data["symbol"],
                "currentFile": data["currentFile"],
                "dependsOn": sorted(symbols[dep_id]["symbol"] for dep_id in data["dependsOn"] if dep_id in symbols),
            }
            for data in symbols.values()
        ),
        key=lambda item: (item["currentFile"]["filename"], int(item["currentFile"]["startLine"]), item["symbol"]),
    )

    return {
        "symbols": ordered_symbols,
        "moves": MOVES,
        "skippedFiles": skipped_files,
    }


if __name__ == "__main__":
    graph = build_graph()
    OUTPUT_PATH.write_text(json.dumps(graph, indent=2) + "\n")
    print(f"wrote {OUTPUT_PATH}")
    print(f"symbols: {len(graph['symbols'])}")
    print(f"moves: {len(graph['moves'])}")
