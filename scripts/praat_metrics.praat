# VoiceLab: real Praat analysis for the Praat console (Praat.exe --run).
# Usage: Praat.exe --run --no-pref-files --utf8 praat_metrics.praat input.wav output.txt full|live
# Versioned ASCII records (VOICELAB_PRAAT_3) with explicit missing-value flags.
# A missing analysis is reported as "W key"; its values are written as unavailable, never guessed.

form VoiceLab Praat metrics
    sentence Input_file
    sentence Output_file
    word Mode full
endform

hop = 0.01
floor = 50
ceiling = 1000
dbReference = 20 * log10 (1 / 2e-5)
live = (mode$ = "live")
if mode$ <> "live" and mode$ <> "full"
    exitScript: "Mode must be full or live"
endif

sound = Read from file: input_file$
if numberOfSelected ("Sound") <> 1
    exitScript: "Input is not a sound"
endif
channels = Get number of channels
rate = Get sampling frequency
samples = Get number of samples
duration = Get total duration
if channels <> 1
    exitScript: "Audio must be mono"
endif
if rate < 8000 or samples < rate * 0.04 or samples > rate * 120
    exitScript: "Audio must be 0.04 to 120 seconds, rate >= 8000 Hz"
endif
rms = Get root-mean-square: 0, 0
peak = Get absolute extremum: 0, 0, "None"
if rms = undefined or peak = undefined
    exitScript: "Non-finite audio samples"
endif

metrics$ = ""
warnings$ = " "

procedure store: .key$, .value
    if .value = undefined
        metrics$ = metrics$ + "M " + .key$ + " 0 0" + newline$
    else
        metrics$ = metrics$ + "M " + .key$ + " 1 " + string$ (.value) + newline$
    endif
endproc

procedure unavailable: .key$
    if index (warnings$, " " + .key$ + " ") = 0
        warnings$ = warnings$ + .key$ + " "
    endif
endproc

# Number printed after "label:" in the Voice report, exactly as printed
# (a unit or "%" after it is not applied). Undefined when the line is absent or prints --undefined--.
procedure reportNumber: .label$
    .value = undefined
    .at = index (report$, .label$ + ":")
    if .at > 0
        .line$ = extractLine$ (mid$ (report$, .at + length (.label$) + 1, length (report$)), "")
        .pattern$ = "^[ \t]*([-+]?([0-9]+(\.[0-9]*)?|\.[0-9]+)([eE][-+]?[0-9]+)?)"
        if index_regex (.line$, .pattern$) = 1
            .value = number (replace_regex$ (.line$, .pattern$ + ".*$", "\1", 1))
        endif
    endif
endproc

# Lines of a one-column Table without the header, each ending in newline$. The Table is removed.
procedure tableText: .table
    .file$ = output_file$ + ".table"
    selectObject: .table
    Save as tab-separated file: .file$
    removeObject: .table
    .text$ = replace$ (readFile$ (.file$), unicode$ (13), "", 0)
    deleteFile: .file$
    .text$ = mid$ (.text$, index (.text$, newline$) + 1, length (.text$))
endproc

# Index of the first interval [a, b) of the silence list that contains t, or 0.
procedure inSilence: .t
    .found = 0
    .i = 1
    while .found = 0 and .i <= silentCount
        if silentStart# [.i] <= .t and .t < silentEnd# [.i]
            .found = .i
        endif
        .i = .i + 1
    endwhile
endproc

@store: "rms_dbfs", 20 * log10 (max (rms, 1e-12))
@store: "peak_dbfs", 20 * log10 (max (peak, 1e-12))
# Digital clipping is a sample property, not a voice estimator in Praat.
selectObject: sound
clipMatrix = Down to Matrix
Formula: "abs (self) >= 0.999"
clipped = Get sum
removeObject: clipMatrix
@store: "clipped_percent", 100 * clipped / samples
@store: "duration", duration

selectObject: sound
pitch = nocheck To Pitch (ac): hop, floor, 15, if live then "no" else "yes" fi, 0.03, 0.45, 0.01, 0.35, 0.14, ceiling
if pitch = undefined
    @unavailable: "pitch"
endif
selectObject: sound
intensity = nocheck To Intensity: floor, hop, "yes"
if intensity = undefined
    @unavailable: "intensity"
endif
selectObject: sound
harmonicity = nocheck To Harmonicity (cc): hop, floor, 0.1, 1.0
if harmonicity = undefined
    @unavailable: "hnr"
endif

# Frame grid: the selected Pitch candidate (candidate 1 after path finding) gives frequency and strength.
if pitch <> undefined
    selectObject: pitch
    frameCount = Get number of frames
    times# = zero# (frameCount)
    frequencies# = zero# (frameCount)
    strengths# = zero# (frameCount)
    for i to frameCount
        times# [i] = Get time from frame number: i
    endfor
    candidates = Tabulate candidates
    candidateMatrix = Down to Matrix
    candidate## = Get all values
    removeObject: candidates, candidateMatrix
    candidateRow = 1
    candidateRows = numberOfRows (candidate##)
    for i to frameCount
        # Rows are ordered by frame; the first row of each frame is the selected candidate.
        while candidateRow <= candidateRows and candidate## [candidateRow, 1] < i
            candidateRow = candidateRow + 1
        endwhile
        if candidateRow > candidateRows or candidate## [candidateRow, 1] <> i
            exitScript: "Unexpected Pitch candidate table"
        endif
        frequencies# [i] = candidate## [candidateRow, 2]
        strengths# [i] = candidate## [candidateRow, 3]
    endfor
else
    frameCount = 0
    t = hop / 2
    while t < duration
        frameCount = frameCount + 1
        t = hop / 2 + frameCount * hop
    endwhile
    times# = zero# (frameCount)
    for i to frameCount
        times# [i] = hop / 2 + (i - 1) * hop
    endfor
    frequencies# = zero# (frameCount)
    strengths# = zero# (frameCount)
endif
voicedCount = 0
for i to frameCount
    if frequencies# [i] > 0
        voicedCount = voicedCount + 1
    endif
endfor
@store: "voiced_percent", if frameCount > 0 then 100 * voicedCount / frameCount else 0 fi

f0Mean = undefined
f0Sd = undefined
f0Min = undefined
f0Max = undefined
f0Median = undefined
f0P05 = undefined
f0P95 = undefined
if pitch <> undefined and voicedCount > 0
    selectObject: pitch
    f0Mean = nocheck Get mean: 0, 0, "Hertz"
    f0Sd = nocheck Get standard deviation: 0, 0, "Hertz"
    f0Min = nocheck Get minimum: 0, 0, "Hertz", "Parabolic"
    f0Max = nocheck Get maximum: 0, 0, "Hertz", "Parabolic"
    f0Median = nocheck Get quantile: 0, 0, 0.5, "Hertz"
    f0P05 = nocheck Get quantile: 0, 0, 0.05, "Hertz"
    f0P95 = nocheck Get quantile: 0, 0, 0.95, "Hertz"
endif
@store: "f0_mean", f0Mean
@store: "f0_sd", f0Sd
@store: "f0_min", f0Min
@store: "f0_max", f0Max
@store: "f0_median", f0Median
@store: "f0_p05", f0P05
@store: "f0_p95", f0P95

hnrMean = undefined
hnrSd = undefined
if harmonicity <> undefined
    selectObject: harmonicity
    hnrMatrix = To Matrix
    hnr## = Get all values
    removeObject: hnrMatrix
    count = 0
    sum = 0
    for i to numberOfColumns (hnr##)
        if hnr## [1, i] <> undefined and hnr## [1, i] > -200
            count = count + 1
            sum = sum + hnr## [1, i]
        endif
    endfor
    if count > 0
        hnrMean = sum / count
        squares = 0
        for i to numberOfColumns (hnr##)
            if hnr## [1, i] <> undefined and hnr## [1, i] > -200
                squares = squares + (hnr## [1, i] - hnrMean) ^ 2
            endif
        endfor
        hnrSd = sqrt (squares / count)
    endif
endif
@store: "hnr_mean", hnrMean
@store: "hnr_sd", hnrSd
intensityMean = undefined
if intensity <> undefined and peak > 1e-12
    selectObject: intensity
    intensityMean = Get mean: 0, 0, "energy"
endif
@store: "intensity_mean", intensityMean

# Per-frame contour: HNR and intensity are sampled at the Pitch frame times.
frameHnr# = zero# (frameCount)
frameHasHnr# = zero# (frameCount)
frameLevel# = zero# (frameCount)
frameHasLevel# = zero# (frameCount)
frameDb# = zero# (frameCount)
frameF1# = zero# (frameCount)
frameF2# = zero# (frameCount)
frameF3# = zero# (frameCount)
for i to frameCount
    if harmonicity <> undefined
        selectObject: harmonicity
        value = Get value at time: times# [i], "cubic"
        if value <> undefined and value > -200
            frameHnr# [i] = value
            frameHasHnr# [i] = 1
        endif
    endif
    if intensity <> undefined
        selectObject: intensity
        value = Get value at time: times# [i], "cubic"
        if value <> undefined
            frameLevel# [i] = value
            frameHasLevel# [i] = 1
        endif
    endif
    frameDb# [i] = if frameHasLevel# [i] then frameLevel# [i] - dbReference else 20 * log10 (max (rms, 1e-12)) fi
endfor

if not live
    pulses = undefined
    if pitch <> undefined
        selectObject: sound, pitch
        pulses = nocheck To PointProcess (cc)
        if pulses = undefined
            @unavailable: "pulses"
        endif
    endif

    jitterLocal = undefined
    jitterAbsolute = undefined
    jitterRap = undefined
    jitterPpq5 = undefined
    jitterDdp = undefined
    shimmerLocal = undefined
    shimmerDb = undefined
    shimmerApq3 = undefined
    shimmerApq5 = undefined
    shimmerApq11 = undefined
    shimmerDda = undefined
    report$ = ""
    if pulses <> undefined
        selectObject: pulses
        jitterLocal = nocheck Get jitter (local): 0, 0, 0.0001, 0.02, 1.3
        jitterAbsolute = nocheck Get jitter (local, absolute): 0, 0, 0.0001, 0.02, 1.3
        jitterRap = nocheck Get jitter (rap): 0, 0, 0.0001, 0.02, 1.3
        jitterPpq5 = nocheck Get jitter (ppq5): 0, 0, 0.0001, 0.02, 1.3
        jitterDdp = nocheck Get jitter (ddp): 0, 0, 0.0001, 0.02, 1.3
        selectObject: sound, pulses
        shimmerLocal = nocheck Get shimmer (local): 0, 0, 0.0001, 0.02, 1.3, 1.6
        shimmerDb = nocheck Get shimmer (local_dB): 0, 0, 0.0001, 0.02, 1.3, 1.6
        shimmerApq3 = nocheck Get shimmer (apq3): 0, 0, 0.0001, 0.02, 1.3, 1.6
        shimmerApq5 = nocheck Get shimmer (apq5): 0, 0, 0.0001, 0.02, 1.3, 1.6
        shimmerApq11 = nocheck Get shimmer (apq11): 0, 0, 0.0001, 0.02, 1.3, 1.6
        shimmerDda = nocheck Get shimmer (dda): 0, 0, 0.0001, 0.02, 1.3, 1.6
        selectObject: sound, pitch, pulses
        report$ = nocheck Voice report: 0, duration, floor, ceiling, 1.3, 1.6, 0.03, 0.45
        if report$ = ""
            @unavailable: "voice_report"
        endif
    endif
    @store: "jitter_local", jitterLocal * 100
    @store: "jitter_absolute", jitterAbsolute * 1e6
    @store: "jitter_rap", jitterRap * 100
    @store: "jitter_ppq5", jitterPpq5 * 100
    @store: "jitter_ddp", jitterDdp * 100
    @store: "shimmer_local", shimmerLocal * 100
    @store: "shimmer_db", shimmerDb
    @store: "shimmer_apq3", shimmerApq3 * 100
    @store: "shimmer_apq5", shimmerApq5 * 100
    @store: "shimmer_apq11", shimmerApq11 * 100
    @store: "shimmer_dda", shimmerDda * 100
    @reportNumber: "Number of pulses"
    @store: "pulse_count", reportNumber.value
    @reportNumber: "Number of periods"
    @store: "period_count", reportNumber.value
    @reportNumber: "Mean period"
    @store: "period_mean", reportNumber.value * 1000
    @reportNumber: "Standard deviation of period"
    @store: "period_sd", reportNumber.value * 1000
    @reportNumber: "Number of voice breaks"
    @store: "voice_break_count", reportNumber.value
    @reportNumber: "Degree of voice breaks"
    @store: "voice_break_percent", reportNumber.value

    gneValue = undefined
    if peak > 1e-12
        selectObject: sound
        gne = nocheck To Harmonicity (gne): 500, 4500, 1000, 500
        if gne = undefined
            @unavailable: "gne"
        else
            gneValue = Get maximum
        endif
    endif
    @store: "gne", gneValue

    cpps = undefined
    if peak > 1e-12
        selectObject: sound
        cepstrum = nocheck To PowerCepstrogram: 60, 0.01, 5000, 50
        if cepstrum = undefined
            @unavailable: "cpps"
        else
            cpps = nocheck Get CPPS: "no", 0.01, 0.001, 60, ceiling, 0.05, "Parabolic", 0.001, 0, "Straight", "Robust"
            if cpps = undefined
                @unavailable: "cpps"
            endif
        endif
    endif
    @store: "cpps", cpps

    formants = undefined
    if voicedCount > 0
        selectObject: sound
        formants = nocheck To Formant (burg): hop, 5, min (5500, rate * 0.45), 0.025, 50
        if formants = undefined
            @unavailable: "formants"
        endif
    endif
    for number to 3
        values# = zero# (frameCount)
        widths# = zero# (frameCount)
        valueCount = 0
        widthCount = 0
        if formants <> undefined
            selectObject: formants
            for i to frameCount
                if frequencies# [i] > 0
                    value = Get value at time: number, times# [i], "hertz", "linear"
                    width = Get bandwidth at time: number, times# [i], "hertz", "linear"
                    if value <> undefined and value > 0
                        valueCount = valueCount + 1
                        values# [valueCount] = value
                        if number = 1
                            frameF1# [i] = value
                        elsif number = 2
                            frameF2# [i] = value
                        else
                            frameF3# [i] = value
                        endif
                    endif
                    if width <> undefined and width > 0
                        widthCount = widthCount + 1
                        widths# [widthCount] = width
                    endif
                endif
            endfor
        endif
        @median: values#, valueCount
        @store: "f" + string$ (number), median.result
        @median: widths#, widthCount
        @store: "b" + string$ (number), median.result
    endfor

    # Silent intervals [start, end) from the Praat Intensity.
    silentCount = 0
    silentStart# = zero# (1)
    silentEnd# = zero# (1)
    silenceOk = 0
    if peak <= 1e-12
        silentCount = 1
        silentStart# [1] = 0
        silentEnd# [1] = duration
        silenceOk = 1
    elsif intensity <> undefined
        selectObject: intensity
        grid = nocheck To TextGrid (silences): -25, 0.25, 0.1, "silent", "sounding"
        if grid = undefined
            @unavailable: "silences"
        else
            silenceOk = 1
            intervals = Get number of intervals: 1
            silentStart# = zero# (intervals)
            silentEnd# = zero# (intervals)
            for i to intervals
                label$ = Get label of interval: 1, i
                if label$ = "silent"
                    silentCount = silentCount + 1
                    silentStart# [silentCount] = Get start time of interval: 1, i
                    silentEnd# [silentCount] = Get end time of interval: 1, i
                endif
            endfor
        endif
    endif
    silentTime = 0
    longPauses = 0
    for i to silentCount
        silentTime = silentTime + (silentEnd# [i] - silentStart# [i])
        if silentEnd# [i] - silentStart# [i] >= 0.25 - 1e-8
            longPauses = longPauses + 1
        endif
    endfor
    @store: "pauses_percent", if silenceOk then 100 * silentTime / duration else undefined fi
    @store: "pause_count", if silenceOk then longPauses else undefined fi
    speakingCount = 0
    speakingEnergy = 0
    speakingSum = 0
    speaking# = zero# (max (frameCount, 1))
    if silenceOk
        for i to frameCount
            @inSilence: times# [i]
            if inSilence.found = 0
                speakingCount = speakingCount + 1
                speaking# [speakingCount] = frameDb# [i]
                speakingEnergy = speakingEnergy + 10 ^ (frameDb# [i] / 10)
                speakingSum = speakingSum + frameDb# [i]
            endif
        endfor
    endif
    speakingDb = undefined
    levelSd = undefined
    if speakingCount > 0
        speakingDb = 10 * log10 (max (speakingEnergy / speakingCount, 1e-24))
        levelMean = speakingSum / speakingCount
        squares = 0
        for i to speakingCount
            squares = squares + (speaking# [i] - levelMean) ^ 2
        endfor
        levelSd = sqrt (squares / speakingCount)
    endif
    @store: "speaking_dbfs", speakingDb
    @store: "level_sd", levelSd

    # A labelled estimate over Praat Intensity, not a built-in syllable recognizer.
    tempo = undefined
    speakingTime = duration - silentTime
    if intensity <> undefined and speakingTime >= 1 and peak > 1e-12
        selectObject: intensity
        levelFrames = Get number of frames
        levelMatrix = Down to Matrix
        level## = Get all values
        removeObject: levelMatrix
        selectObject: intensity
        env# = zero# (levelFrames)
        for i to levelFrames
            # Seven-frame moving average with edge padding.
            sum = 0
            for k from i - 3 to i + 3
                sum = sum + level## [1, min (max (k, 1), levelFrames)]
            endfor
            env# [i] = sum / 7
        endfor
        threshold = env# [1]
        for i from 2 to levelFrames
            threshold = max (threshold, env# [i])
        endfor
        threshold = threshold - 25
        dip = env# [1]
        last = -1
        count = 0
        for i from 2 to levelFrames - 1
            v = env# [i]
            t = Get time from frame number: i
            dip = min (dip, v)
            if v > threshold and v >= env# [i - 1] and v > env# [i + 1] and v - dip >= 3 and t - last >= 0.1
                @inSilence: t
                if inSilence.found = 0
                    count = count + 1
                    last = t
                    dip = v
                endif
            endif
        endfor
        tempo = count / speakingTime
    endif
    @store: "syllable_rate_estimate", tempo
endif

procedure median: .v#, .n
    .result = undefined
    if .n > 0
        .part# = zero# (.n)
        for .i to .n
            .part# [.i] = .v# [.i]
        endfor
        .sorted# = sort# (.part#)
        if .n mod 2 = 1
            .result = .sorted# [(.n + 1) / 2]
        else
            .result = (.sorted# [.n / 2] + .sorted# [.n / 2 + 1]) / 2
        endif
    endif
endproc

# Output is assembled in memory and written once at the end, so a failed run leaves no
# partial result. Long texts are built from short pieces: every Praat concatenation copies.
output$ = "VOICELAB_PRAAT_3" + newline$ + "META Praat.exe " + praatVersion$ + newline$ + metrics$
if frameCount > 0
    # Text is produced by a compiled Table formula: a script loop over every value is far slower.
    formula$ = """F "" + string$ (times# [row])"
    formula$ = formula$ + " + "" "" + string$ (frequencies# [row])"
    formula$ = formula$ + " + "" "" + string$ (strengths# [row])"
    formula$ = formula$ + " + "" "" + string$ (frameDb# [row])"
    formula$ = formula$ + " + "" "" + string$ (frameHasHnr# [row])"
    formula$ = formula$ + " + "" "" + string$ (frameHnr# [row])"
    formula$ = formula$ + " + "" "" + string$ (frameHasLevel# [row])"
    formula$ = formula$ + " + "" "" + string$ (frameLevel# [row])"
    formula$ = formula$ + " + "" "" + string$ (frameF1# [row])"
    formula$ = formula$ + " + "" "" + string$ (frameF2# [row])"
    formula$ = formula$ + " + "" "" + string$ (frameF3# [row])"
    lines = Create Table with column names: "frames", frameCount, "line"
    Formula: "line", formula$
    @tableText: lines
    output$ = output$ + tableText.text$
endif

# Bounded display rasters from native Praat power spectra, no padding.
# The actual grid travels with every raster; quantization is only for display.
if not live
    for w to 2
        window = if w = 1 then 0.005 else 0.025 fi
        maximum = min (5000, rate / 2)
        selectObject: sound
        spectrum = nocheck To Spectrogram: window, maximum, max (0.005, duration / 1599), 20, "Gaussian"
        if spectrum = undefined
            # For example a 40 ms selection cannot hold a 50 ms Gaussian window.
            @unavailable: if w = 1 then "spectrogram_5ms" else "spectrogram_25ms" fi
        else
            power = To Matrix
            columns = Get number of columns
            rows = Get number of rows
            x1 = Get x of column: 1
            dx = Get column distance
            y1 = Get y of row: 1
            dy = Get row distance
            if columns > 1600 or rows > 1024
                exitScript: "Unexpected spectrogram grid size"
            endif
            top = Get maximum
            if top > 0
                Formula: "round (min (max ((10 * log10 (max (self / top, 1e-300)) + 60) / 60, 0), 1) * 255)"
            else
                Formula: "0"
            endif
            # Two lower-case hex digits per pixel, frequency rows in order, as one line.
            pixels = Create Table with column names: "raster", rows * columns, "hex"
            pixel$ = "object [power, (row - 1) div columns + 1, (row - 1) mod columns + 1]"
            Formula: "hex", "mid$ (""0123456789abcdef"", " + pixel$ + " div 16 + 1, 1) + mid$ (""0123456789abcdef"", " + pixel$ + " mod 16 + 1, 1)"
            removeObject: spectrum, power
            @tableText: pixels
            raster$ = replace$ (tableText.text$, newline$, "", 0)
            output$ = output$ + "S " + string$ (window) + " " + string$ (columns) + " " +
            ... string$ (rows) + " " + string$ (x1) + " " + string$ (dx) + " " + string$ (y1) + " " +
            ... string$ (dy) + " " + string$ (maximum) + newline$ + "D " + raster$ + newline$
        endif
    endfor
endif

# Sorted, unique list of unavailable analyses, as in the reference implementation.
if warnings$ <> " "
    list = Create Strings as tokens: warnings$, " "
    Sort
    count = Get number of strings
    for i to count
        key$ = Get string: i
        output$ = output$ + "W " + key$ + newline$
    endfor
endif
writeFile: output_file$, output$ + "END" + newline$
