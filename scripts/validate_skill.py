#!/usr/bin/env python3
"""Validate the open-source performance-patterns skill tree."""

from __future__ import annotations

import argparse
import pathlib
import re
import sys


FORBIDDEN_SKILL_DOCS = {
    "README.md",
    "CHANGELOG.md",
    "INSTALLATION_GUIDE.md",
    "QUICK_REFERENCE.md",
}

RESOURCE_PREFIXES = (
    "agents/",
    "guidelines/",
    "library/",
    "patterns/",
    "references/",
    "scripts/",
    "triggers/",
)


def fail(errors: list[str], message: str) -> None:
    errors.append(message)


def parse_frontmatter(text: str) -> dict[str, str] | None:
    match = re.match(r"^---\r?\n(.*?)\r?\n---\r?\n", text, re.S)
    if not match:
        return None

    result: dict[str, str] = {}
    lines = match.group(1).splitlines()
    current_key: str | None = None
    buffer: list[str] = []

    def flush() -> None:
        nonlocal current_key, buffer
        if current_key is not None:
            result[current_key] = "\n".join(buffer).strip()
        current_key = None
        buffer = []

    for line in lines:
        key_match = re.match(r"^([A-Za-z0-9_-]+):\s*(.*)$", line)
        if key_match and not line.startswith(" "):
            flush()
            current_key = key_match.group(1)
            value = key_match.group(2)
            if value == ">-":
                buffer = []
            else:
                buffer = [value.strip()]
            continue
        if current_key is not None:
            buffer.append(line.strip())
    flush()
    return result


def iter_markdown_files(root: pathlib.Path) -> list[pathlib.Path]:
    files = sorted(root.rglob("*.md"))
    llms = root / "llms.txt"
    if llms.is_file():
        files.append(llms)
    return files


def check_markdown_links(repo_root: pathlib.Path, errors: list[str]) -> None:
    link_re = re.compile(r"\[[^\]]+\]\(([^)]+)\)")
    code_path_re = re.compile(
        r"`((?:" + "|".join(re.escape(p) for p in RESOURCE_PREFIXES) + r")[^`\s,;)]+)`"
    )

    for path in iter_markdown_files(repo_root):
        text = path.read_text(encoding="utf-8")
        base = path.parent

        for target in link_re.findall(text):
            if re.match(r"^[a-zA-Z][a-zA-Z0-9+.-]*:", target):
                continue
            if target.startswith("#"):
                continue
            clean = target.split("#", 1)[0]
            if not clean:
                continue
            if not (base / clean).exists():
                rel = path.relative_to(repo_root)
                fail(errors, f"{rel}: missing markdown link target {target!r}")

        if "skills/performance-patterns" in path.as_posix():
            skill_root = repo_root / "skills" / "performance-patterns"
            for target in code_path_re.findall(text):
                clean = target.split("#", 1)[0]
                if "<" in clean or "*" in clean:
                    continue
                if not (skill_root / clean).exists():
                    rel = path.relative_to(repo_root)
                    fail(errors, f"{rel}: missing resource path {target!r}")


def validate(repo_root: pathlib.Path, skill_rel: pathlib.Path) -> list[str]:
    errors: list[str] = []
    skill_dir = repo_root / skill_rel
    skill_md = skill_dir / "SKILL.md"

    if not skill_dir.is_dir():
        fail(errors, f"skill directory not found: {skill_rel}")
        return errors
    if not skill_md.is_file():
        fail(errors, f"missing {skill_rel / 'SKILL.md'}")
        return errors

    text = skill_md.read_text(encoding="utf-8")
    frontmatter = parse_frontmatter(text)
    if frontmatter is None:
        fail(errors, "SKILL.md is missing YAML frontmatter")
    else:
        keys = set(frontmatter)
        if keys != {"name", "description"}:
            fail(errors, f"SKILL.md frontmatter must contain only name and description, got {sorted(keys)}")
        name = frontmatter.get("name", "")
        if name != skill_dir.name:
            fail(errors, f"skill name {name!r} does not match directory {skill_dir.name!r}")
        if not re.match(r"^[a-z0-9-]{1,63}$", name):
            fail(errors, f"invalid skill name {name!r}")
        description = frontmatter.get("description", "")
        if len(description) < 80:
            fail(errors, "description is too short to trigger reliably")
        if len(description) > 1600:
            fail(errors, "description is very long; keep trigger metadata concise")

    for forbidden in FORBIDDEN_SKILL_DOCS:
        if (skill_dir / forbidden).exists():
            fail(errors, f"human-facing doc must not live inside the skill: {skill_rel / forbidden}")

    if not (skill_dir / "agents" / "openai.yaml").is_file():
        fail(errors, "missing agents/openai.yaml")

    check_markdown_links(repo_root, errors)
    return errors


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument(
        "--repo",
        default=".",
        help="repository root, default: current directory",
    )
    parser.add_argument(
        "--skill",
        default="skills/performance-patterns",
        help="skill directory relative to repo root",
    )
    args = parser.parse_args()

    repo_root = pathlib.Path(args.repo).resolve()
    errors = validate(repo_root, pathlib.Path(args.skill))

    if errors:
        for error in errors:
            print(f"ERROR: {error}", file=sys.stderr)
        return 1

    print("Open-source skill validation passed.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
