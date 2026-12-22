"""Gera build/compile_commands.json a partir dos projetos do Visual Studio que o CMake já gerou (config Release|x64).

O gerador Visual Studio do CMake não escreve compile_commands.json, e sem ele o IntelliSense do VS Code não sabe os
includes, defines e o padrão C++ de cada arquivo e acusa erros que o MSVC não dá. Este script lê os .vcxproj de build/port
e build/launcher e escreve uma entrada por arquivo fonte, com os mesmos flags do build.

Uso: python scripts/Gerar-CompileCommands.py   (rode de novo depois de um configure que mude fontes, includes ou defines)
Os arquivos gerados (src/generated-*, native/original/vu/generated) ficam de fora: são dezenas de milhares e o
IntelliSense cai na configuração padrão de .vscode/c_cpp_properties.json para eles.
"""
import glob
import json
import os
import re
import sys
import xml.etree.ElementTree as ET

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__))).replace("\\", "/")
CL = "C:/Program Files (x86)/Microsoft Visual Studio/2022/BuildTools/VC/Tools/MSVC/14.44.35207/bin/Hostx64/x64/cl.exe"
NS = {"m": "http://schemas.microsoft.com/developer/msbuild/2003"}
SKIP = ("/ThirdParty/", "/CMakeFiles/", "/generated-", "/native/original/vu/generated/")


def split_options(text):
    return [a.strip('"') for a in re.findall(r'"[^"]*"|\S+', text)]


def project_entries(path):
    tree = ET.parse(path)
    root = tree.getroot()
    cfg = None
    for group in root.findall("m:ItemDefinitionGroup", NS):
        if "Release|x64" in group.get("Condition", ""):
            cfg = group.find("m:ClCompile", NS)
    if cfg is None:
        return []

    def text(tag):
        node = cfg.find("m:" + tag, NS)
        return node.text if node is not None and node.text else ""

    includes = [x for x in text("AdditionalIncludeDirectories").split(";") if x and not x.startswith("%")]
    defines = [x for x in text("PreprocessorDefinitions").split(";") if x and not x.startswith("%") and "CMAKE_INTDIR" not in x]
    options = [o for o in split_options(text("AdditionalOptions").replace("%(AdditionalOptions)", "")) if o]
    std = {"stdcpp20": "/std:c++20", "stdcpp17": "/std:c++17", "stdcpplatest": "/std:c++latest"}.get(text("LanguageStandard"), "")
    base = os.path.dirname(path)
    entries = []
    for item in root.iter("{%s}ClCompile" % NS["m"]):
        source = item.get("Include")
        if not source or not source.lower().endswith((".c", ".cc", ".cpp", ".cxx")):
            continue
        full = os.path.normpath(os.path.join(base, source)).replace("\\", "/")
        if any(part in full for part in SKIP) or not os.path.exists(full):
            continue
        args = [CL, "/c"]
        if std and not full.lower().endswith(".c"):
            args.append(std)
        args += ["/utf-8", "/EHsc"]
        args += ["/I" + i for i in includes]
        args += ["/D" + d for d in defines]
        args += options
        args.append(full)
        entries.append({"directory": ROOT, "file": full, "arguments": args})
    return entries


def main():
    projects = glob.glob(os.path.join(ROOT, "build", "port", "**", "*.vcxproj"), recursive=True)
    projects += glob.glob(os.path.join(ROOT, "build", "launcher", "**", "*.vcxproj"), recursive=True)
    entries = {}
    for project in projects:
        norm = project.replace("\\", "/")
        if any(part in norm for part in ("/ThirdParty/", "/CMakeFiles/")):
            continue
        for entry in project_entries(project):
            entries.setdefault(entry["file"], entry)  # first project that builds the file wins
    out = os.path.join(ROOT, "build", "compile_commands.json")
    with open(out, "w", encoding="utf-8") as f:
        json.dump(list(entries.values()), f, indent=1, ensure_ascii=False)
    print(f"{len(entries)} arquivos -> {out}")


if __name__ == "__main__":
    sys.exit(main())
