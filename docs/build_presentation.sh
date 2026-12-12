#!/usr/bin/env bash
# Build the Beamer deck, from inside the distrobox if necessary.
#
#     ./docs/build_presentation.sh
#
# Two passes are needed for the frame counter and the PDF outlines.
set -euo pipefail

cd "$(dirname "$0")"
name="${1:-presentation}"

if command -v pdflatex >/dev/null 2>&1; then
    pdflatex=(pdflatex)
else
    pdflatex=(./host-pdflatex.sh)
fi

for _ in 1 2; do
    "${pdflatex[@]}" -interaction=nonstopmode -halt-on-error "$name.tex" >/dev/null
done

rm -f "$name.aux" "$name.log" "$name.out" "$name.nav" "$name.snm" "$name.toc"
echo "wrote $(pwd)/$name.pdf"
