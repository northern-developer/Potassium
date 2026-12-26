# Reporting defects and vulnerabilities

## Which versions

Fixes go into the next release. The latest published release is the
one maintained; `docs/KNOWN_DEFECTS.md` lists every defect found in a
published release, with the versions it affects.

## A defect

Open an issue on the repository's
[issue tracker](https://github.com/northern-developer/Potassium/issues), with:

- `ptasm --version`;
- the machine file (`-m`), or its name if ptasm ships it;
- the command line;
- a source as small as you can make it that shows the defect;
- what ptasm wrote, and what it should have written (the bytes, or the
  reference assembler's object).

Say whether the output is wrong (bytes, relocations, symbols or
sections that differ from what the source and machine file say) or a
message is: wrong output is the most serious kind, since nothing
reports it.

## A vulnerability

For anything that shouldn't be public until fixed (a crash on a
crafted source or machine file that could be exploited, say), use
GitHub's private vulnerability reporting:
[report a vulnerability](https://github.com/northern-developer/Potassium/security/advisories/new)
(the repository's **Security** tab, **Report a vulnerability**). Please
don't open a public issue for it.

## Checking a download

Each file of a GitHub Release, from 0.3.1, has a signature beside it
(`<file>.sig`), made with the key in `docs/qualification/allowed_signers`;
each release's tag is signed with it too, from 0.2.5. To check a file, you
need only the Release's files and this repository's `allowed_signers`. Take
`allowed_signers` from the release's signed tag, not from the Release page
beside the file, so the key and the file don't come from the same place:

```sh
curl -fsSL -o allowed_signers \
    https://raw.githubusercontent.com/northern-developer/Potassium/v<V.R.m>/docs/qualification/allowed_signers
ssh-keygen -Y verify -f allowed_signers \
    -I Northern.Developer.45th@gmail.com -n file \
    -s ptasm-<V.R.m>-linux-x86_64.tar.gz.sig < ptasm-<V.R.m>-linux-x86_64.tar.gz
```

Replace `<V.R.m>` with the release's version. `ssh-keygen` comes with
OpenSSH's client (`openssh-client` on Debian and Ubuntu), which a minimal
system may lack.

`docs/GETTING_STARTED.md`, "Verifying a release", says how to check a
tag, and where else to confirm the key.

## What happens next

A report is acknowledged on GitHub within 14 days. A confirmed defect that reached a
release gets an entry in `docs/KNOWN_DEFECTS.md` with its fix, and the
CHANGELOG's "Output changes" lists any change a fix makes to output.
