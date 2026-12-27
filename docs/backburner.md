# Heist backburner

Ideas deferred for future consideration. Entries are not scheduled for a build.

## Offline stem separation

- Status — deferred
- Workflow — split a loaded audio file locally, preview the stems, then send selected results to pads or layers.
- First candidate — Open-Unmix UMX-HQ for drums, bass, vocals and other. The [published weights](https://zenodo.org/records/3370489) list MIT.
- Further exploration — individual kick, snare and hi-hat separation would be particularly useful for Heist. Verify suitable model weights and redistribution terms before integration.
- Consider native inference, processing time, model size and Intel/Apple Silicon support before implementation.

## Microtonic preset import

- Status — deferred
- Explore importing Sonic Charge Microtonic presets into Aftershock by translating supported synthesis parameters.
- Map oscillator, pitch sweep, amplitude envelope, noise and filter settings where equivalents exist. Document any approximations.
- Use reference audio from the user's Microtonic installation to check the translation if work resumes.
