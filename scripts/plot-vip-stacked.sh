#!/usr/bin/env bash
# Regenerate the paper's Figure 6 (Images/eval:vip_stacked.pdf) from the gem5 final ticks in stats/.
#
#   ./plot-vip-stacked.sh [OUTPUT.pdf]        (default: vip_stacked.pdf, not in git)
#
# Needs only pdflatex with pgfplots, libertine and newtx (TeX Live). The figure is drawn at the paper's text width
# (506 pt) in its font (Linux Libertine), so it is placed without scaling. For each VIP-Bench workload, every bar is
# normalized to native execution and stacks, from the bottom:
#   native (1), data confidentiality (se/na), compiler (opt/na), memory (no-hash/na), hash (dash/na),
#   authenticated encryption (dash-ae/na),
# where opt = dash-opt-no-hash. The number above each bar is dash/na (without authenticated encryption), and
# the black line marks dash-ideal/na. When a step makes the program faster (e.g., the compiler step in
# Parrando), its segment has no height and the later segments start below the previous top.
# The GEOMEAN bar uses the geometric mean of each configuration's ratio to native.
#
# The script also prints the summary numbers quoted in the paper's text, so they can be checked against it.
set -eu
cd "$(dirname "$0")"
STATS=stats
OUT=${1:-vip_stacked.pdf}
WORK=$(mktemp -d)
trap 'rm -rf "$WORK"' EXIT

# benchmark id -> label on the x axis (alphabetical by label, as in the paper)
LABELS="bubble-sort:Bubble-Sort distinctness:Distinctness edit-distance:Edit-Distance
eulers-number-approx:Eulers-Approx flood-fill:Flood-Fill fft-int:FFT-Int gradient-descent:Gradient-Descent
kadane:Kadane kepler-calc:Kepler-Calc lda:LDA mersenne:Mersenne minspan:Min-Span mnist-cnn:Mnist-CNN
nonlinear-nn:Nonlinear-NN nr-solver:NR-Solver parrando:Parrando rad-to-degree:Rad-to-Degree
shortest-path:Shortest-Path string-search:String-Search tea-cipher:Tea-Cipher triangle-count:Triangle-Count"

tick() {  # tick CONFIG BENCHMARK
  local t
  t=$(awk -F, -v b="$2" '$1 == b { print $2 }' "$STATS/final-ticks-$1.csv")
  [ -n "$t" ] || { echo "missing: $1 $2" >&2; exit 1; }
  echo "$t"
}

# One row per workload: label na se opt nohash dash ae ideal
for e in $LABELS; do
  b=${e%%:*}; l=${e#*:}
  echo "$l $(tick na "$b") $(tick se "$b") $(tick dash-opt-no-hash "$b") $(tick dash-no-hash "$b") \
$(tick dash "$b") $(tick dash-ae "$b") $(tick dash-ideal "$b")"
done > "$WORK/ticks.txt"

# Bars as ratios to native; last row is the geometric mean.
awk '
  { n++; lab[n] = $1
    for (k = 3; k <= 8; k++) { r[n, k] = $k / $2; lg[k] += log(r[n, k]) }
    memse += ($5 - $4) / $3 }
  END {
    for (i = 1; i <= n; i++)
      printf "%s %.6f %.6f %.6f %.6f %.6f %.6f\n", lab[i], r[i,3], r[i,4], r[i,5], r[i,6], r[i,7], r[i,8]
    printf "GEOMEAN"; for (k = 3; k <= 8; k++) printf " %.6f", exp(lg[k] / n); printf "\n"
    printf "%.4f\n", memse / n > "/dev/stderr"
  }' "$WORK/ticks.txt" > "$WORK/bars.txt" 2> "$WORK/memse.txt"

# Summary numbers used in the text.
awk -v memse="$(cat "$WORK/memse.txt")" '
  $1 == "GEOMEAN" { se = $2; opt = $3; nh = $4; d = $5; ae = $6; id = $7 }
  $1 != "GEOMEAN" { r = $5 / $2; if (min == "" || r < min) min = r; if (r > max) max = r
                    hs[$1] = $5 - $4; cs[$1] = ($3 - $2) / $2 }
  END {
    printf "Geometric means over native: SE %.2fx, Dash %.2fx, Dash with AE %.2fx, idealized %.2fx\n", se, d, ae, id
    printf "Geometric means over SE:     Dash %.2fx, Dash with AE %.2fx, idealized %.2fx\n", d / se, ae / se, id / se
    printf "AE adds %.2fx over native and %.2fx over SE\n", ae - d, (ae - d) / se
    printf "Dash/SE across workloads: %.2fx to %.2fx\n", min, max
    printf "Memory overhead, mean of (no-hash - opt)/SE: %.2fx\n", memse
    printf "Hash segment over native: Eulers-Approx %.2fx, Tea-Cipher %.2fx\n", hs["Eulers-Approx"], hs["Tea-Cipher"]
    printf "Compiler step vs SE: Parrando %+.1f%%, Distinctness %+.1f%%, Min-Span %+.1f%%\n", \
           100 * cs["Parrando"], 100 * cs["Distinctness"], 100 * cs["Min-Span"]
  }' "$WORK/bars.txt"

# pgfplots figure: one group of rectangles per bar.
{
cat <<'EOF'
\documentclass[10pt,border=0pt]{standalone}
\usepackage[T1]{fontenc}
\usepackage[semibold]{libertine}
\usepackage[libertine]{newtxmath}
\usepackage{pgfplots}
\pgfplotsset{compat=1.15}
\definecolor{cNative}{HTML}{FFFFFF}
\definecolor{cConf}{HTML}{A6A6A6}
\definecolor{cComp}{HTML}{C49A00}
\definecolor{cMem}{HTML}{FFE27A}
\definecolor{cHash}{HTML}{EE9A4D}
\definecolor{cAE}{HTML}{7B3F14}
\begin{document}
\begin{tikzpicture}
\begin{axis}[
  width=517pt, height=4.9cm, scale only axis=false,
  ymin=0, ymax=15, ytick={0,3,...,15},
  ylabel={Performance Slowdown\\Over Native}, ylabel style={font=\footnotesize, align=center},
  xmin=0.4, xmax=22.6, xtick={1,...,22}, xtick style={draw=none},
  x tick label style={rotate=45, anchor=north east, font=\footnotesize\bfseries, inner sep=1pt},
  tick label style={font=\footnotesize},
  ymajorgrids=true, major grid style={gray!45, line width=0.3pt},
  minor y tick num=2, yminorgrids=true, minor grid style={gray!20, line width=0.25pt}, minor tick length=0pt,
  axis line style={black}, clip=false,
  legend style={at={(0.5,1.02)}, anchor=south, legend columns=-1, font=\footnotesize, draw=black,
    /tikz/every even column/.append style={column sep=5pt}},
  legend image code/.code={\draw[#1, draw=black] (0cm,-0.1cm) rectangle (0.25cm,0.12cm);},
]
\addlegendimage{fill=cNative}\addlegendentry{Native}
\addlegendimage{fill=cConf}\addlegendentry{Data Confidentiality}
\addlegendimage{fill=cComp}\addlegendentry{Compiler}
\addlegendimage{fill=cMem}\addlegendentry{Memory}
\addlegendimage{fill=cHash}\addlegendentry{Hash}
\addlegendimage{fill=cAE}\addlegendentry{Authenticated Encryption}
\addlegendimage{legend image code/.code={\draw[black, line width=1pt] (0cm,0cm) -- (0.3cm,0cm);}}
\addlegendentry{Idealized Model}
EOF
awk '
  function seg(x, lo, hi, col) { if (hi > lo) printf "\\draw[fill=%s, draw=black, line width=0.3pt] (axis cs:%.2f,%.4f) rectangle (axis cs:%.2f,%.4f);\n", col, x - 0.3, lo, x + 0.3, hi }
  { i++; lab[i] = $1
    se = $2; opt = $3; nh = $4; d = $5; ae = $6; id = $7
    seg(i, 0, 1, "cNative"); seg(i, 1, se, "cConf"); seg(i, se, opt, "cComp")
    seg(i, opt, nh, "cMem"); seg(i, nh, d, "cHash"); seg(i, d, ae, "cAE")
    printf "\\draw[black, line width=1.1pt] (axis cs:%.2f,%.4f) -- (axis cs:%.2f,%.4f);\n", i - 0.42, id, i + 0.42, id
    top = ae; if (d > top) top = d; if (nh > top) top = nh
    printf "\\node[font=\\scriptsize, anchor=south, inner sep=1.5pt] at (axis cs:%d,%.4f) {%.2f};\n", i, top, d }
  END {
    printf "\\draw[densely dotted] (axis cs:%.1f,0) -- (axis cs:%.1f,15);\n", i - 0.5, i - 0.5
    printf "\\pgfplotsset{xticklabels={"
    for (k = 1; k <= i; k++) printf "%s%s", lab[k], (k < i ? "," : "")
    printf "}}\n"
  }' "$WORK/bars.txt"
cat <<'EOF'
\end{axis}
\end{tikzpicture}
\end{document}
EOF
} > "$WORK/fig.tex"

# xticklabels must be set before the axis is drawn: move the generated \pgfplotsset into the axis options.
labels=$(grep -o 'xticklabels={[^}]*}' "$WORK/fig.tex")
sed -i "/\\\\pgfplotsset{xticklabels=/d; s|  xmin=0.4,|  $labels,\n  xmin=0.4,|" "$WORK/fig.tex"

(cd "$WORK" && pdflatex -interaction=nonstopmode -halt-on-error fig.tex > fig.log 2>&1) \
  || { tail -30 "$WORK/fig.log" >&2; exit 1; }
mkdir -p "$(dirname "$OUT")"
cp "$WORK/fig.pdf" "$OUT"
echo "wrote $OUT"
