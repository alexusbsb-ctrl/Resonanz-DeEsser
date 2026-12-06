# Resonanz DeEsser (VST3 · Windows)

De-esser com **physical modeling**:
- **Detector modal**: banda-passante (SVF TPT) + banco de 3 ressonadores massa-mola amortecidos que modelam as ressonâncias do trato vocal responsáveis pela sibilância. *Tension* controla o tempo de ressonância.
- **Atuador massa-mola-amortecedor**: a redução de ganho é o deslocamento de uma massa virtual puxada pelo detector. *Mass* = inércia/ataque, *Damping* = liberação/overshoot (1.0 = amortecimento crítico).
- Modos **Split** (reduz só a banda sibilante) e **Wide**, **Listen**, Mix, Output, Range, Threshold, Frequency, Width Q.

## Segurança de saída
- `juce::ScopedNoDenormals` (FTZ/DAZ) em todo `processBlock`.
- Sanitização de NaN/Inf e flush de denormais em estados de filtro, atuador e em cada amostra de saída.
- **Soft clipper** (tanh acima de 80% do teto) + **peak limiter** com release suave e brickwall final no *Ceiling*.

## Compilar
**GitHub**: envie o projeto para um repositório; o workflow `.github/workflows/build-windows.yml` compila em `windows-latest` e publica o `.vst3` em *Actions → Artifacts*. Também pode ser disparado manualmente (*Run workflow*).

**Local (Windows, VS 2022 + CMake 3.22+)**:
```
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
```
Saída: `build/ResonanzDeEsser_artefacts/Release/VST3/Resonanz DeEsser.vst3` → copie para `C:\Program Files\Common Files\VST3`.
