"""Only synthetic Windows stat views and mocked descriptors; no files or PE load."""

from __future__ import annotations

import hashlib
import stat
from pathlib import Path
from types import SimpleNamespace
from unittest import mock

import flitzzip_original_store_stage_b_materialize as materialize
from flitzzip_original_store_stage_b import BodyPin, Refusal

DATA = b"abc"
PIN = BodyPin(len(DATA), hashlib.sha256(DATA).hexdigest())
PARENT = (7, 9, stat.S_IFDIR)
PATH = Path("member.exe")


def info(*, named: bool, extent: int = 3, mtime: int = 31, ctime: int | None = None) -> SimpleNamespace:
    return SimpleNamespace(
        st_dev=7,
        st_ino=11,
        st_mode=stat.S_IFREG | (0o777 if named else 0o666),
        st_nlink=1,
        st_size=extent,
        st_mtime_ns=mtime,
        st_ctime_ns=(17 if named else 29) if ctime is None else ctime,
        st_birthtime_ns=17,
        st_file_attributes=32,
    )


def changed(row: SimpleNamespace, **fields: int) -> SimpleNamespace:
    return SimpleNamespace(**(vars(row) | fields))


def refuse(code: str, action) -> None:
    try:
        action()
    except Refusal as exc:
        assert str(exc) == code, (str(exc), code)
    else:
        raise AssertionError(code)


def main() -> None:
    named, held = info(named=True), info(named=False)
    initial, opened = materialize.windows_relation(PATH, named, held, "PAIR")
    assert initial[:5] == opened[:5]
    assert initial[6] == 17 and opened[6] == 29
    assert initial[7] != opened[7] and initial[-1] == opened[-1] == 17
    count = 0
    for side, field, value in (
        ("named", "st_dev", 0),
        ("held", "st_ino", 12),
        ("named", "st_mode", stat.S_IFREG | 0o666),
        ("held", "st_nlink", 2),
        ("named", "st_size", 4),
        ("held", "st_mtime_ns", 32),
        ("named", "st_ctime_ns", 18),
        ("held", "st_birthtime_ns", 18),
        ("named", "st_file_attributes", 32 | 0x400),
        ("held", "st_ctime_ns", 0),
        ("held", "st_mode", stat.S_IFREG | 0o777),
        ("held", "st_file_attributes", 32 | 0x1000),
    ):
        left = changed(named, **{field: value}) if side == "named" else named
        right = changed(held, **{field: value}) if side == "held" else held
        refuse("PAIR", lambda left=left, right=right: materialize.windows_relation(PATH, left, right, "PAIR"))
        count += 1

    def read_case(named_rows, held_rows, data_rows, code, expected_reads) -> None:
        with (
            mock.patch.object(materialize, "dirsafe", return_value=PARENT),
            mock.patch.object(materialize, "ordinary", side_effect=named_rows),
            mock.patch.object(materialize.os, "open", return_value=123),
            mock.patch.object(materialize.os, "fstat", side_effect=held_rows),
            mock.patch.object(materialize, "read_fd", side_effect=data_rows) as reads,
            mock.patch.object(materialize.os, "close") as closed,
        ):

            def action():
                return materialize.read_owned_windows(PATH, len(DATA), PIN)

            if code is None:
                assert action() == (DATA, initial)
            else:
                refuse(code, action)
            assert reads.call_count == expected_reads
            closed.assert_called_once_with(123)

    read_case([named] * 4, [held] * 3, [DATA] * 2, None, 2)
    read_case([named, changed(named, st_birthtime_ns=18)], [held] * 2, [DATA], "FILE_FIRST_NAMED", 1)
    read_case([named], [held, changed(held, st_ctime_ns=30)], [DATA], "FILE_REPEAT", 1)
    read_case([named] * 3 + [changed(named, st_mtime_ns=32)], [held] * 3, [DATA] * 2, "FILE_REPEAT", 2)
    count += 3

    empty_named = info(named=True, extent=0)
    empty_held = info(named=False, extent=0)
    written_held = info(named=False, mtime=35, ctime=40)
    before_close = info(named=True)
    after_close = info(named=True, mtime=35)
    closed_mark = materialize.windows_witness(after_close, "PAIR")

    def write_case(named_rows, held_rows, code, expected_reads, reopen, reopened=None) -> None:
        witness = closed_mark if reopened is None else reopened
        with (
            mock.patch.object(materialize, "dirsafe", return_value=PARENT),
            mock.patch.object(materialize, "ordinary", side_effect=named_rows),
            mock.patch.object(materialize.os, "open", return_value=124),
            mock.patch.object(materialize.os, "fstat", side_effect=held_rows),
            mock.patch.object(materialize.os, "write", return_value=len(DATA)) as writes,
            mock.patch.object(materialize.os, "fsync") as flush,
            mock.patch.object(materialize, "read_fd", side_effect=[DATA] * expected_reads) as reads,
            mock.patch.object(materialize.os, "close") as closed,
            mock.patch.object(materialize, "read_owned_windows", return_value=(DATA, witness)) as verified,
        ):

            def action():
                return materialize.write_owned_windows(PATH, DATA, PIN)

            if code is None:
                action()
            else:
                refuse(code, action)
            writes.assert_called_once()
            flush.assert_called_once_with(124)
            closed.assert_called_once_with(124)
            assert reads.call_count == expected_reads
            if reopen:
                verified.assert_called_once_with(PATH, len(DATA), PIN)
            else:
                verified.assert_not_called()

    good_named = [empty_named, before_close, before_close, before_close, after_close]
    good_held = [empty_held, written_held, written_held, written_held]
    write_case(good_named, good_held, None, 2, True)
    write_case(
        [empty_named, before_close, changed(before_close, st_birthtime_ns=18)],
        good_held[:3],
        "OUTPUT_FIRST_NAMED",
        1,
        False,
    )
    write_case(
        good_named[:4] + [changed(after_close, st_ctime_ns=18)],
        good_held,
        "OUTPUT_CLOSE_IDENTITY",
        2,
        False,
    )
    write_case(
        good_named[:2],
        [empty_held, written_held, changed(written_held, st_ctime_ns=41)],
        "OUTPUT_REPEAT",
        1,
        False,
    )
    write_case(
        good_named,
        good_held,
        "OUTPUT_REPEAT",
        2,
        True,
        closed_mark[:5] + (36,) + closed_mark[6:],
    )
    count += 4
    assert count == 19
    print(
        "FLITZ_STAGE_B_WINDOWS_DUAL_VIEW synthetic_pair=1 read_positive=1 write_positive=1 "
        "refusals=19 first_named=YES same_held=YES close_finalize=EXACT "
        "physical=NO native_identity=UNASSESSED loader=UNASSESSED rights=UNASSESSED"
    )


if __name__ == "__main__":
    main()
