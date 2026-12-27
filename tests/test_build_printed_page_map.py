from tools.build_printed_page_map import apply_estimator, header_numbers, resolve_volume


def column_pages(pairs):
    return {page: set(numbers) for page, numbers in pairs.items()}


def header(text):
    return f'<pagina><bloco tipo="cabecalho" script="latino" bbox="0,0,1000,60">{text}</bloco></pagina>'


def test_header_numbers_ignore_fascicle_pagination_only_for_po():
    raw = header("10 ZACHARIE LE SCHOLASTIQUE. [110]")
    assert header_numbers(raw, "page") == {10}
    assert header_numbers(header("75] RÉSURRECTION. 191"), "page") == {191}
    assert header_numbers(raw, "column") == {10, 110}


def test_resolves_regular_columns_and_infers_a_misread_header():
    pages = column_pages({n: {2 * n + 7, 2 * n + 8} for n in range(100, 112)})
    pages[105] = {17, 218}
    resolved = resolve_volume(pages, "column")
    assert resolved[104] == (215, False)
    assert resolved[105] == (217, True)


def test_resolves_facing_pages_that_repeat_column_numbers():
    pages = column_pages({n: {2 * (n // 2) + 9, 2 * (n // 2) + 10} for n in range(300, 320)})
    resolved = resolve_volume(pages, "column")
    assert [resolved[n][0] for n in range(300, 304)] == [309, 309, 311, 311]


def test_does_not_accept_a_run_of_misread_hundreds():
    pages = column_pages({n: {2 * n - 33, 2 * n - 32} for n in range(170, 210)})
    for page in range(188, 192):
        pages[page] = {number + 200 for number in pages[page]}
    resolved = resolve_volume(pages, "column")
    assert resolved[189] == (345, True)


def test_leaves_unsupported_pages_out():
    assert resolve_volume(column_pages({1: {5, 6}, 2: set(), 3: {40, 41}}), "column") == {}


def test_estimator_fills_only_validated_gaps_and_overrides_win():
    def item(page, guess, validated=False, warnings=()):
        return {
            "file_seq": page,
            "best_guess": guess,
            "sequence_validation": {"validated": validated},
            "warnings": list(warnings),
        }

    resolved = {1: (11, False), 2: (13, False)}
    apply_estimator(
        resolved,
        [
            item(1, [99, 100], validated=True),
            item(2, [15, 16], warnings=["override_applied"]),
            item(3, [17, 18], validated=True),
            item(4, [19, 20]),
        ],
    )
    assert resolved == {1: (11, False), 2: (15, False), 3: (17, True)}
