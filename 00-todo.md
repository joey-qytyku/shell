# TODO

- Pattern matching:

- Correct lexicographic sorting of glob matches with paths
- Use reserved char for path separator (for easy portability, not because it is more correct for pattern match or anything)



- Switch to `defn` for file-scoped functions
    - Use grammar: `defn [args] (...)`
    - No local functions or closures
    - Function literals can use the word `do` since UNIX reserves it
        - It is just a code block that doesn't execute immediately
          Internally it is like a function pointer and in theory schedulable
- Pattern matching
- Associative arrays using a balanced binary tree (feel free to borrow algos)
    - This makes sorting quick
- String sorting
    - Consider using a binary tree but not balanced
    - Some filesystems will sort the data, which is adversarial.
    - In such cases, it is better to start at the center and start adding entries, which should effectively autobalance
    - Other filesystems have no sorting (FAT) and others use a different method (ext4 uses hash-tree which doesn't sort.) Starting from the middle should be fine.
- Structure types
- Managed heap with 28-bit addressing
    - Free list
    - Consider the downsides too
- Use the grave mark as the scope resolution
- Support: `$()` in both patterns and strings.
    - I don't like this though. Is there a better way?
    - The thing is, it won't matter inside a string, and it will be considered
      part of the pattern because it starts with $ and is parsed differently,
      making it a pattern instead!
- `{$x}` will be the method of inserting variables, since '}' isn't a varchar.
- Single quote string as most literal literal (good for regex!) and allows multiple lines
- ^n is a newline, ^N is a proper escape
- Do something about ^^
- Discriminated unions for polymorphism, and pattern matching
- BEAM VM style threads scheduled by the VM
- Object streams using the read command, serialization format

# Done
