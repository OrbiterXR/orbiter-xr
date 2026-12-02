# Doc

LaTeX sources for the user manual, technical reference and developer manual. Built to PDF only with `-DORBITER_MAKE_DOC=ON`.

- Needs MiKTeX (installed for all users), LibreOffice for ODT/DOC conversion, and Doxygen.
- If doc steps fail, rebuild with `--jobs 1`: the converters are not thread-safe.
