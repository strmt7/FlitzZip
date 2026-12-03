# Use FlitzZip

The Queue holds the files, folders and archives selected for an operation.
Use **Add files**, **Add folder**, or drag local items into the Queue.
Checkboxes determine which items participate; selecting a row and checking it
are separate actions.

In File Explorer, choose **Open with** and select **FlitzZip** to open a new
window with the selected file in its Queue. If FlitzZip is missing from the list, browse to the
installed or portable `bin\FlitzZip.exe`. You can also pass local files or folders
to `FlitzZip.exe`. Quote paths that contain spaces. Relative paths resolve from
the current directory. The Queue shows each selected path once and waits for you
to choose an operation. If a startup item is unavailable, the status explains
why the selection could not be added.

## Create an archive

1. Add the source files or folders to the Queue and check the items to include.
2. Open **Compress**, choose the destination and archive name, and select a format.
3. Choose the available compression options and start the operation.
4. Check the result in **History**. Keep the source files until you have verified
   the archive and restored important contents independently.

Only supported creation formats appear in the format selector. Options that do
not apply to a format are disabled. The
[format matrix](archive-format-support.md) describes each format's capabilities.
Compatibility formats use CPU adapters; native FLZIP provides the GPU path.

## Choose compression settings

The numeric efforts trade computation for a larger compression search budget.
A higher effort does not guarantee a smaller archive for every input. Small or
already-compressed files can gain little and may grow because an archive also
stores metadata.

For native FLZIP, the compression method selects the required or preferred HIP
policy. Required HIP reports an error if the requested work cannot run on the
GPU. Preferred HIP permits the documented CPU path.

### Neutron star mode

Neutron is separate from efforts 1–9 and prioritizes the smallest complete
representation found by its additional GPU search. It appears below effort 9
only when a compatible AMD HIP GPU is detected and the required-GPU setting is
enabled. It always requires real GPU execution.

This mode can take substantially more time. Its benefit depends on the workload;
read the [measured results](neutron-public-corpus-benchmark.md) and
[mode description](neutron-star-mode-research.md) before choosing it for a large job.

## Extract an archive

1. Add the archives to **Queue** and check the ones to restore.
2. Open **Extract** and choose a **Destination**. A batch uses a separate
   destination directory for each archive and resolves conflicting archive names.
3. Choose **Preview**. Review the counts for existing files and blocked paths.
   Select a row to see its source, destination and size. Use the scroll bar or
   arrow keys to browse. Home and End move to the first or last row.
4. Choose **Back** or press Escape. Review the overwrite policy and leave
   **Validate before publishing** on to check each archive's complete staged
   output before merging it into the destination.
5. Choose **Start** and review the result in **History**. For a recovery
   rehearsal, compare the restored filenames and bytes with the original files
   or a saved manifest before using the results.

### Check the selected archives

**Checking selected archives...** means FlitzZip is still checking the paths
in the Queue. Preview and Start become available together. If a checked archive
disappears, becomes inaccessible or is replaced by a folder, the **Archive
path** field identifies it. Restore the file or uncheck its row to extract the
other selected archives.

The Queue selects archive candidates by filename extension. When the checked
files share a detected format, Extract displays it. For a renamed or extensionless
file that the Queue cannot select, use the CLI to identify and restore it.
[Identify an archive and check its capabilities](cli.md#check-readiness-and-inspect-archives)

To restore a FLZIP archive on a PC without a compatible AMD GPU, open
**Settings**, turn off **Require AMD GPU acceleration**, then choose **Apply**.
Return to **Extract** to use CPU fallback. Compatibility formats already use the CPU.

### Review names and overwrite decisions

Preview leaves the destination untouched. A format without an inventory reader
shows that state in its own row.

**Member name encoding** starts at **Format default**. FlitzZip uses Windows
ANSI for unmarked TAR names and UTF-8 for AR, DEB, CPIO and RPM names, including
their supported compressed variants. If a TAR from a UTF-8 system previews
the wrong names, choose **UTF-8**, preview again, then start extraction. For an
older CPIO or AR written in this PC's ANSI code page, choose **Windows ANSI**.
Select **Format default** to restore each archive's own default in a mixed
batch. TAR paths declared in PAX metadata keep their declared encoding.
A screen reader can read the field and the current value. The field is
unavailable while the checked selection has no eligible archive format.

**Overwrite policy** is a two-choice combo box. With a screen reader, expand
the field, choose **Ask before overwriting** or **Overwrite without asking**,
and read back the current selection before starting. Choosing a policy leaves
the destination files untouched.

The default overwrite policy shows the number of known matches and the path of
the first matching file. A destination with only unrelated files can proceed
without confirmation. An occupied destination still prompts when the reader
cannot list its members. Choose an empty destination if you want to compare
the restore before replacing files.

With **Validate before publishing** on, extraction and validation finish in a
private directory for each archive. The merge publishes one file at a time.
Cancellation or an I/O failure during a merge can leave earlier files in place.
In a batch, earlier archives can also finish before a later one fails.
[Troubleshoot extraction or publication](troubleshooting.md#extraction-or-publication-fails)

## Verify and inspect a result

The **Security** page checks archive paths and payload integrity, then shows the
result. FLZIP, ZIP, supported ZIPX, 7z, basic ISO 9660, plain and compressed TAR, CPIO and
CPIO.GZ, AR libraries, Debian package containers, supported XAR and RPM
payloads, and standalone Gzip, Bzip2, Zstandard, XZ, lzip, LZMA-Alone and Unix Compress use read-only
verification. Debian packages report their outer archive members.
For other extractable formats, the page validates through temporary extraction.
**Verify archive after writing** reads back private output before replacing
the destination. All formats currently offered on the **Compress** page support it.

SHA-256 hashing and Microsoft Defender scanning are optional checks. Hashing
detects byte changes when compared with a trusted reference. Defender scanning
requires the corresponding Windows service; a failed or timed-out scan is
reported as a failure. These options do not establish that every archive is safe.

## Progress, cancellation and settings

The status bar reports operation progress. Cancellation requests stop work
cooperatively and preserve the reported completion state; allow cleanup to finish
before starting a replacement operation. **History** records successes, failures
and the associated details. History and the persistent log display local time using
the time-zone rules for the date of each event.

Change preferences on **Settings**, then choose **Apply** to persist them.
**Show operation summary** opens the relevant History result after an operation.
The **System** page reports GPU availability and current CPU, GPU, RAM and I/O
observations; an unavailable reading is distinct from an observed zero.

For a scriptable workflow, use the [CLI guide](cli.md). For an error, see
[troubleshooting](troubleshooting.md).
