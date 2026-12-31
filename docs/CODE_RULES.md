Follow these rules strictly for all code generation, refactoring, and edits.

1. Verbose Code Comments

• Explain "What" and "Why": Every comment must explain both what the code is doing and why it is necessary.
• Assume Zero Prior Knowledge: Write all comments for a reader who has no prior knowledge of this codebase, the hardware/devices involved, or external technical papers/datasheets.
• Self-Contained Algorithm Explanations: Explain complex features, hardware interactions, and algorithms in plain, self-contained terms directly in the comments rather than referencing external documentation.
• Granular Function Documentation: Do not just add a header comment to a function. Add inline block comments explaining every distinct logical step or block inside the function body.

2. Constants, Enums, and Data Structures

• No Magic Values: Never use hardcoded "magic" numbers or strings in logic. Extract all literal values into named constants or enums.
• Document Every Constant: Write a complete comment for every constant explaining its purpose, units (if applicable), and why that specific value is used.
• Document Every Enum Value: Write a complete comment for every individual member inside an enum, explaining what state or condition it represents.
• Document Every Struct/Union Member: Write a complete comment for every individual field/member inside a struct or union, explaining its purpose, expected data format, and role in the data structure.

3. Function and Method Documentation

• Give every declaration and every definition its own explicit, detailed comment immediately above the signature. This applies to public and private functions, methods, inline helpers, callbacks, entry points, tests and shell functions. A shared comment, a header declaration or a descriptive name cannot replace the comment on a definition.
• Explain what the function does, why it exists and when to call it. Describe each parameter by name, including units, valid ranges, required initialization, ownership and lifetime where applicable. For shell functions, include positional arguments and shared variables.
• State what the caller receives, including return values, output buffers, state changes and side effects. Explain relevant failure paths, blocking behavior, timing, concurrency and call order. Describe the algorithm or protocol choices needed to understand the implementation.
• Keep declaration comments focused on the caller's contract and definition comments focused on how the implementation fulfills it. Both must stand alone. Keep the inline block comments required by section 1 and update all affected comments when behavior changes.

4. Separation of Concerns

• Give each source file one cohesive responsibility. Keep application policy, device protocols and reusable data operations in separate modules when they change independently.
• Keep shared output coordination limited to lifecycle, input delivery and dispatch. Give each supported output type its own implementation file for its state, timing and hardware operations. Keep switch assignments and colour choices outside device drivers.
• Define data types and operations in the module that owns their meaning. For example, keep pixel colours and brightness calculations independent of output pins, switch assignments and wire formats.
• Expose only the declarations callers need through the owning module's header. Keep implementation details private and pass configuration explicitly where it varies between callers.

5. Clang Formatting

• Follow the repository's .clang-format for all C and C++ sources and headers. Run clang-format --style=file -i on changed files and verify with clang-format --style=file --dry-run --Werror.
• ColumnLimit: 0 removes the line length limit. Keep statements, signatures and calls on one line where the configured style permits. Remove unnecessary manual breaks before formatting because Clang can preserve them.
• ReflowComments: false preserves comment layout. Write complete sentences without wrapping at an arbitrary width. Use paragraph breaks to separate distinct ideas.
• Use empty parentheses for functions with no parameters in C23. Keep required callback parameter types and omit names for unused parameters. Use the Clang-Tidy modernize-redundant-void-arg check where supported. Check C sources with rg -n '\(\s*void\s*\)|void\s*\*\s*unused\b' main components -g '*.[ch]' because clang-format only controls layout.
