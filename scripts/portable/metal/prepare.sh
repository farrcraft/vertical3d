# The Metal trial's own ways to turn a C++ source into one text of Metal's language, and to compile
# such a text. metal.sh reads this file. It sets the variables named here in capitals first.

# Preprocesses a source with the stand-ins for the standard headers, so that one text holds all of
# it. The marks of each line's file stay in, so an error names the kernel's own file.
gather() {
    local source="$1" out="$2"
    "$HOSTCXX" -x c++ -std=c++17 -E -nostdinc -w -D__METAL_VERSION__=410 -I"$TRIAL/std" -I"$ROOT" -isystem "$INCLUDES" "$source" -o "$out" 2> "$out.log"
}

# What each rung of the ladder adds to the one below it.
rung_name() {
    case "$1" in
        0) echo "as it is" ;;
        1) echo "+ names" ;;
        2) echo "+ constants" ;;
        3) echo "+ glm's function pointers" ;;
        4) echo "+ concepts" ;;
        5) echo "+ address spaces" ;;
    esac
}

# Rewrites a gathered text for Metal, as little as the rung says:
#   0 nothing
#   1 names that are Metal's own words, and the types it does not have
#   2 variables at namespace scope and static members, which must be in the constant space
#   3 glm's parameters that are pointers to functions
#   4 concepts, which become true, and temporaries of an aggregate in a conditional expression. A
#     branch that asks whether a type has a member is then always taken, and is an error where the
#     type has none
#   5 references and pointers, which languages before 4.1 want an address space on
rewrite() {
    local rung="$1" from="$2" out="$3"
    {
        cat << 'PRELUDE'
#include <metal_stdlib>
#pragma METAL fp contract(off)
#define V3D_ENTRY kernel
PRELUDE
        if [ "$rung" -gt 0 ]; then
            cat << 'PRELUDE'
struct Double_ {
    float value;
    constexpr Double_(float from) : value(from) {}
    constexpr operator float() const { return value; }
};
struct LongDouble_ {
    float value;
    constexpr LongDouble_(float from) : value(from) {}
    constexpr operator float() const { return value; }
};
template <typename R> struct Unused_ {
    template <typename... A> R operator()(A...) const { return R(0); }
};
template <typename T, typename... A> T make_(A... values) { return T { values... }; }
PRELUDE
        fi
        perl -e '
my ($rung) = @ARGV; shift @ARGV;
my ($file, $inside, %concepts, %changed) = ("", 0);
while (my $line = <STDIN>) {
    if ($line =~ /^#/) {
        $file = $1 if $line =~ /^#\s*(?:line\s+)?\d+\s+"([^"]*)"/;
        print $line;
        next;
    }
    my $was = $line;
    if ($rung == 0) {
        print $line;
        next;
    }
    $line =~ s/\b(kernel|vertex|fragment|half|constant)\b/$1_/g;
    $line =~ s/\blong double\b/LongDouble_/g;
    $line =~ s/\bdouble\b/Double_/g;
    $line =~ s/\b(0[xX][0-9a-fA-F]+|\d+)ULL\b/$1UL/g;
    $line =~ s/\bunsigned long long(?: int)?\b/ulong/g;
    $line =~ s/\b(?:signed )?long long(?: int)?\b/long/g;
    $changed{names}++ if $line ne $was;
    if ($rung >= 2) {
        $was = $line;
        $line =~ s/^(\s*)static\s+(constexpr|const)\s+(?=[^()]*(?:=|\{|;))/$1static $2 constant /
            or $line =~ s/^(?:inline\s+|static\s+)?(constexpr|const)\s+(?=[^()]*(?:=|\{))/$1 constant /;
        $changed{constants}++ if $line ne $was;
    }
    if ($rung >= 3) {
        $was = $line;
        # a pointer to one that takes one value has no other form beside it, and the rest have a template
        $line =~ s/^(\s*)(.*\bcall\()R ?\(\*Func\) ?\(T x\)/$1template <typename F_> $2F_ Func/;
        $line =~ s/\bcall\((\w+) ?\(\*Func\) ?\([^)]*\)/call(Unused_<$1> Func/;
        $line =~ s/(\bfunctor\w+<.*?>::call\()([\w:]+),/$1\[\](auto... a_) { return $2(a_...); },/;
        $changed{"glm'\''s function pointers"}++ if $line ne $was;
    }
    if ($rung >= 4) {
        $was = $line;
        if ($inside) {
            $inside = 0 if $line =~ /^\};/;
            $line = "\n";
        } elsif ($line =~ /^concept (\w+) = /) {
            $concepts{$1} = 1;
            $inside = $line !~ /;$/;
            $line = "constexpr constant bool $1 = true;\n";
        }
        $line =~ s/((?:\b\w+::)*(\b\w+))(?= \w+ ?[,>])/exists $concepts{$2} ? "typename" : $1/ge if $line =~ /^\s*template ?</;
        $line =~ s/\bif constexpr \(requires.*\) \{$/if constexpr (true) {/;
        $changed{concepts}++ if $line ne $was;
        $was = $line;
        $line =~ s/( \? .* : )((?:\w+::)*[A-Za-z]\w*) \{ (.*) \};$/$1make_<$2>($3);/;
        $changed{conditionals}++ if $line ne $was;
    }
    if ($rung >= 5 && $line !~ /\bdevice\b/) {
        $was = $line;
        my $space = $file =~ m{kernel/Array\.h$} ? "device" : "thread";
        my $templated = qr/(?:<[^&*]*>)?/;
        my $named = $file =~ m{/glm/} ? qr/[TUVP]/ : qr/[A-Z]\w*/;
        my $type = qr/(?<![\w.])(?:[\w:]+$templated const|const [\w:]+$templated|(?:[a-z_]\w*::)*[A-Z]\w*$templated|(?:glm::)?(?:vec|mat|qua)(?:\d\w*|$templated)|(?:std::)?u?int(?:\d+_t)?|float|bool|void|char|genType)/;
        my $pointed = qr/(?<![\w.])(?:const [\w:]+$templated|(?:[a-z_]\w*::)*$named$templated|(?:glm::)?vec$templated|(?:std::)?u?int(?:\d+_t)?|float|bool|void|char)/;
        $line =~ s/($type) ?&(?![&=])(?= ?(?:\w|,|\)|>))/$1 $space &/g;
        $line =~ s/($pointed) ?\*(?= ?(?:const )?\w+ ?(?:[,;)={]|\[|$))/$1 $space */g;
        $line =~ s/($type) ?\(&(?= ?\w*\)\[)/$1 $space (&/g;
        $line =~ s/ ?\*>\(/ $space *>(/g;
        $changed{pointers}++ if $line ne $was;
    }
    print $line;
}
print STDERR join(", ", map { "$changed{$_} lines of $_" } sort keys %changed), "\n";
' "$rung" < "$from" 2> "$out.changes"
    } > "$out"
}

# Compiles a text with the device's own compiler. It gives no library, so LIBRARY names the text,
# and a program that opens it compiles it again.
compile_here() {
    local text="$1" language="$2" maths="$3"
    LIBRARY="$text"
    [ -x "$BIN/compile" ] || { echo "the program compile did not build" > "$text.$language.log"; return 1; }
    limited 180 "$BIN/compile" "$text" "$language" "$maths" > "$text.$language.log" 2>&1
}

# Compiles a text to a library with the command-line compiler, and names it in LIBRARY.
compile_ahead() {
    local text="$1" language="$2" maths="$3" log="$1.$2.log" flag="-fno-fast-math"
    [ "$maths" = fast ] && flag="-ffast-math"
    LIBRARY="$text.$language.$maths.metallib"
    rm -f "$LIBRARY"
    limited 180 xcrun metal -c "-std=metal$language" "$flag" -w -ferror-limit=0 -o "$text.air" "$text" > "$log" 2>&1 || return 1
    limited 60 xcrun metallib -o "$LIBRARY" "$text.air" >> "$log" 2>&1
}

# Compiles a text with the device's own compiler where that takes the language, since a library from
# the command line may be made for a later macOS than this one. DEVICE lists what the device takes.
compile() {
    case " $DEVICE " in
        *" $2 "*) compile_here "$@" ;;
        *) compile_ahead "$@" ;;
    esac
}

# How many errors a log holds.
count_errors() {
    grep -c 'error: ' "$1" || true
}

# The commonest errors of a log. Those that differ only in what they name count as one kind, and the
# first of a kind is printed in full, with its place and the line of source there. A pattern as the
# third argument takes only the errors whose place it matches.
kinds_of_error() {
    perl -e '
my ($log, $most, $pattern, $work, $root) = @ARGV;
my (%count, %first, @kinds, $wants);
open(my $lines, "<", $log) or exit;
while (my $line = <$lines>) {
    chomp $line;
    if ($line !~ /^(?:no library: )?(.*?):? ?(?:fatal )?error: (.*)$/) {
        $first{$wants}[2] = $line if defined $wants && $line =~ /\S/;
        $wants = undef;
        next;
    }
    my ($place, $message) = ($1, $2);
    $wants = undef;
    next if $pattern && $place !~ /$pattern/;
    (my $kind = $message) =~ s/\x27[^\x27]*\x27/X/g;
    next if $count{$kind}++;
    push @kinds, $kind;
    $place =~ s{^(?:\Q$work\E/include|\Q$root\E)/}{};
    $first{$kind} = [$message, $place, ""];
    $wants = $kind;
}
@kinds = sort { $count{$b} <=> $count{$a} } @kinds;
for my $kind (splice(@kinds, 0, $most)) {
    my ($message, $place, $source) = @{$first{$kind}};
    $source =~ s/^\s+(?:\d+ \|\s*)?//;
    printf "%8d %s\n         at %s: %s\n", $count{$kind}, substr($message, 0, 300), $place, substr($source, 0, 160);
}
' "$1" "$2" "${3:-}" "$WORK" "$ROOT"
}
