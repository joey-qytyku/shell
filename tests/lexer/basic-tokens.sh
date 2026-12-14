#!/bin/bash
set -e

test_string_running=''
test_string_expect=''
test_string_got=''

function error_message {
    echo '=========================[Input string]=========================='
    echo $test_string_running
    echo '=========================[  Expected  ]=========================='
    echo $test_string_expect
    echo '=========================[    Got     ]=========================='
    echo $test_string_got
}


# First argument is input string, second is the expect
function Pass {
    test_string_running=$1
    test_string_expect=$2
    test_string_got=$(./test-lex $1)

    if [[ $? == 1 ]]; then
        echo 'Test should have passed, but failed
        error_message
    fi
}

# Negative tests don't return any tokens because they fail.
function Fail {
    ./test-lex $1
    test_string_running=$1
    test_string_expect='Negative test, no output expected'
    test_string_got='Negative test, no output expected'

    if [[ $? != 1 ]]; then
        echo 'Test should have failed, but passed'
        error_message
    fi
}

Pass '123' 'T_int'

Pass '*' 'T_patrn'

Pass '$EXAMPLE/foo/bar' 'T_patrn'

# Double quote strings are concatenated and create a pattern token.
Pass 'C:\"Program Files"\Roblox\RobloxPlayerBeta.exe' 'T_Patrn'

Pass '123abc' 'T_sym'

# This would be the text '!|%$*' as a symbol, regardless of the pattern
# characters.
Pass '!^|^%^$^*' 'T_sym'

Pass 'defn f [x y] (
    return add $x $y
)' \
'T_sym T_sym T_lsb T_sym T_sym T_rsb T_lpar T_nl T_sym T_sym T_var T_var T_nl T_rpar'
