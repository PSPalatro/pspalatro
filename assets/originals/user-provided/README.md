# User-Provided Assets

This directory holds copyrighted game assets that the user must supply
themselves. **These files are gitignored — never commit them to the repository.**

## Why this exists

The PSPalatro project is a fan port of Balatro to the PlayStation Portable.
The original PSPalatro repository was subject to a DMCA takedown on
October 5, 2025 due to inclusion of copyrighted Balatro assets.

To mitigate DMCA risk, all copyrighted assets have been moved out of the
repository. Contributors must provide their own legitimate copy of Balatro.

## Setup

Run the setup script from the repository root:

```sh
bash scripts/setup_user_assets.sh
```

The script will:
1. Detect if your Balatro installation is already in place
2. Prompt for the path if not found
3. Offer to symlink (preferred) or copy the directory
4. Validate that the assets look correct

## Expected structure

```
assets/user-provided/
└── Balatro V0.11/
    └── game.love          # The original Balatro .love archive
```

The default expected path is:
`assets/user-provided/Balatro V0.11/game.love`

This is the same archive that was previously committed directly to the
repository root, now relocated for legal safety.

## Legal note

These assets are copyrighted by LocalThunk / Playstack. They are required
for the PSP port to function but must never be committed to this repository.
See [the copyrighted-assets policy](../../../CONTRIBUTING.md#copyrighted-assets) for the full legal posture.

By placing assets in this directory, you affirm that you own a legitimate
copy of Balatro and are using these assets for personal, non-commercial
porting purposes.
