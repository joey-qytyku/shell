source _helper_

Pass '123'\
'T_int
'

Pass '*' \
'T_patrn
'

Pass '$EXAMPLE/foo/bar' \
'T_patrn
'

# Double quote strings are concatenated and create a pattern token.
Pass 'C:\"Program Files"\Roblox\RobloxPlayerBeta.exe' \
'T_Patrn
'

Pass '123abc' \
'T_sym
'

# This would be the text '!|%$*' as a symbol, regardless of the pattern
# characters.
Pass '!^|^%^$^*' \
'T_sym
'

Pass \
'defn f [x y] (
    return add $x $y
)' \
'T_nl
T_sym
T_sym
T_lsb
T_sym
T_sym
T_rsb
T_lpar
T_nl
T_sym
T_sym
T_var
T_var
T_nl
T_rpar
'
