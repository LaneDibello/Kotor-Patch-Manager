# K1 Displaced Trigger Geometry Fix

Salk (with ChatGPT and Codex assistance) · 1.0.0 · KotOR I · Windows x86 · 1.03

This patch corrects a longstanding bug in the original game that can cause polygonal triggers to activate when a character is nowhere near their actual boundaries.

Under certain geometric conditions, the game can incorrectly determine that a character is standing inside a trigger. Depending on the scripts associated with that trigger, this can result in premature encounters, unexpected party relocations or other unintended events.

One such occurrence was investigated in the Dune Sea on Tatooine, where a party member standing almost 76 game units outside an encounter trigger was incorrectly classified as being inside it.

This patch corrects the underlying engine calculation globally, benefiting both original and custom game content that relies on it.

The original handling of characters standing exactly on trigger boundaries is preserved. Spherical triggers remain unaffected.

The patch is entirely standalone and requires no additional scripts, models or modifications to game resources.

## Implementation

One KPM replace hook covers six bytes at `0x0058CEAE` in the polygon branch of the shared containment function. Its guard is `8B 81 94 02 00 00`. The spherical branch and the separate segment intersection routine are unchanged.

When the character’s X coordinate matches a vertex, the original crossing test can count the shared endpoint twice. The replacement first checks the XY bounding box and uses a half-open crossing test with exact orientation for finite binary32 inputs. This avoids an arbitrary tolerance at a vertex. Exact edge and vertex cases, nonfinite coordinates and polygons with fewer than three vertices fall back to the original calculation. The native fallback resumes at `0x0058CEB4`. No area resources are replaced.

## Configuration and compatibility

Enable this patch in KotOR Patch Manager and apply. There are no options, additional files, DLLs or dependencies. Disable it and reapply to remove it. Only one version of this patch should be enabled. Check any other mod changing the same containment function for compatibility.

The reviewed versions of K1 Revised Mines (0.13.1), K1 Improved Companion Movement (0.1.0) and K1 Improved Creature Pathfinding (0.3.3) use separate hook locations. Static checks found no conflicts with this fix. None of those patches is required.

The supported executable is identified by its original SHA-256 digest. Check the fingerprint even if the game reports version 1.03. Other executable builds are unverified.

```text
761f9466f456a83909036baebb5c43167d722387be66e54617ba20a8c49e9886
```

## Verification

The standalone classifier was compared with a rational reference on 25 Dune Sea polygons, including 29,286 indexed-order cases, with 8,000 additional stress cases. A reconstruction of the original calculation classified the captured exterior point as inside. The replacement returned outside there and on both adjacent representable X values. Tests intentionally concentrate on vertex alignment. They give no estimate of the frequency in ordinary play.

## Credits

**Author:** Salk

Developed with the assistance of OpenAI's ChatGPT and Codex, including technical investigation, implementation, independent review and compatibility verification.
