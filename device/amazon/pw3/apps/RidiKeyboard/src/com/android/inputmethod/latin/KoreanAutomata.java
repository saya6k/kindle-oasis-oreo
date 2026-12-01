/*
 * Copyright (C) 2026
 * SPDX-License-Identifier: Apache-2.0
 */
package com.android.inputmethod.latin;

/** Minimal two-set Korean automata for an e-reader keyboard. */
final class KoreanAutomata {
    static final class Result {
        final String committed;
        final String composing;

        Result(final String committed, final String composing) {
            this.committed = committed;
            this.composing = composing;
        }
    }

    private static final char[] INITIAL_JAMO = {
            'ㄱ', 'ㄲ', 'ㄴ', 'ㄷ', 'ㄸ', 'ㄹ', 'ㅁ', 'ㅂ', 'ㅃ', 'ㅅ',
            'ㅆ', 'ㅇ', 'ㅈ', 'ㅉ', 'ㅊ', 'ㅋ', 'ㅌ', 'ㅍ', 'ㅎ'
    };
    private static final char[] MEDIAL_JAMO = {
            'ㅏ', 'ㅐ', 'ㅑ', 'ㅒ', 'ㅓ', 'ㅔ', 'ㅕ', 'ㅖ', 'ㅗ', 'ㅘ',
            'ㅙ', 'ㅚ', 'ㅛ', 'ㅜ', 'ㅝ', 'ㅞ', 'ㅟ', 'ㅠ', 'ㅡ', 'ㅢ', 'ㅣ'
    };

    private int mInitial = -1;
    private int mMedial = -1;
    private int mFinal;

    boolean hasComposing() {
        return mInitial >= 0 || mMedial >= 0;
    }

    void reset() {
        mInitial = -1;
        mMedial = -1;
        mFinal = 0;
    }

    String getComposing() {
        if (mInitial >= 0 && mMedial >= 0) {
            return String.valueOf((char) (0xAC00 + ((mInitial * 21 + mMedial) * 28) + mFinal));
        }
        if (mInitial >= 0) {
            return String.valueOf(INITIAL_JAMO[mInitial]);
        }
        if (mMedial >= 0) {
            return String.valueOf(MEDIAL_JAMO[mMedial]);
        }
        return "";
    }

    Result input(final int compatibilityJamo) {
        final int initial = indexOf(INITIAL_JAMO, compatibilityJamo);
        if (initial >= 0) {
            return inputConsonant(initial);
        }
        final int medial = indexOf(MEDIAL_JAMO, compatibilityJamo);
        if (medial >= 0) {
            return inputVowel(medial);
        }
        return new Result("", getComposing());
    }

    String backspace() {
        if (mFinal != 0) {
            final int firstFinal = firstFinalOfCompound(mFinal);
            mFinal = firstFinal != 0 ? firstFinal : 0;
        } else if (mMedial >= 0) {
            final int firstMedial = firstMedialOfCompound(mMedial);
            mMedial = firstMedial >= 0 ? firstMedial : -1;
        } else {
            mInitial = -1;
        }
        return getComposing();
    }

    private Result inputConsonant(final int nextInitial) {
        String committed = "";
        if (!hasComposing()) {
            mInitial = nextInitial;
        } else if (mInitial >= 0 && mMedial < 0) {
            committed = getComposing();
            mInitial = nextInitial;
        } else if (mInitial < 0) {
            committed = getComposing();
            mMedial = -1;
            mInitial = nextInitial;
        } else if (mFinal == 0) {
            final int nextFinal = initialToFinal(nextInitial);
            if (nextFinal != 0) {
                mFinal = nextFinal;
            } else {
                committed = getComposing();
                mInitial = nextInitial;
                mMedial = -1;
            }
        } else {
            final int compoundFinal = combineFinal(mFinal, nextInitial);
            if (compoundFinal != 0) {
                mFinal = compoundFinal;
            } else {
                committed = getComposing();
                mInitial = nextInitial;
                mMedial = -1;
                mFinal = 0;
            }
        }
        return new Result(committed, getComposing());
    }

    private Result inputVowel(final int nextMedial) {
        String committed = "";
        if (!hasComposing()) {
            mMedial = nextMedial;
        } else if (mInitial < 0) {
            final int compoundMedial = combineMedial(mMedial, nextMedial);
            if (compoundMedial >= 0) {
                mMedial = compoundMedial;
            } else {
                committed = getComposing();
                mMedial = nextMedial;
            }
        } else if (mMedial < 0) {
            mMedial = nextMedial;
        } else if (mFinal == 0) {
            final int compoundMedial = combineMedial(mMedial, nextMedial);
            if (compoundMedial >= 0) {
                mMedial = compoundMedial;
            } else {
                committed = getComposing();
                mInitial = -1;
                mMedial = nextMedial;
            }
        } else {
            final int oldInitial = mInitial;
            final int oldMedial = mMedial;
            final int firstFinal = firstFinalOfCompound(mFinal);
            final int movedInitial;
            if (firstFinal != 0) {
                movedInitial = secondInitialOfCompound(mFinal);
                committed = compose(oldInitial, oldMedial, firstFinal);
            } else {
                movedInitial = finalToInitial(mFinal);
                committed = compose(oldInitial, oldMedial, 0);
            }
            mInitial = movedInitial;
            mMedial = nextMedial;
            mFinal = 0;
        }
        return new Result(committed, getComposing());
    }

    static int mapTwoSetKey(final int codePoint, final boolean shifted) {
        final char key = Character.toLowerCase((char) codePoint);
        final boolean useShift = shifted || Character.isUpperCase((char) codePoint);
        switch (key) {
            case 'q': return useShift ? 'ㅃ' : 'ㅂ';
            case 'w': return useShift ? 'ㅉ' : 'ㅈ';
            case 'e': return useShift ? 'ㄸ' : 'ㄷ';
            case 'r': return useShift ? 'ㄲ' : 'ㄱ';
            case 't': return useShift ? 'ㅆ' : 'ㅅ';
            case 'y': return 'ㅛ';
            case 'u': return 'ㅕ';
            case 'i': return 'ㅑ';
            case 'o': return useShift ? 'ㅒ' : 'ㅐ';
            case 'p': return useShift ? 'ㅖ' : 'ㅔ';
            case 'a': return 'ㅁ';
            case 's': return 'ㄴ';
            case 'd': return 'ㅇ';
            case 'f': return 'ㄹ';
            case 'g': return 'ㅎ';
            case 'h': return 'ㅗ';
            case 'j': return 'ㅓ';
            case 'k': return 'ㅏ';
            case 'l': return 'ㅣ';
            case 'z': return 'ㅋ';
            case 'x': return 'ㅌ';
            case 'c': return 'ㅊ';
            case 'v': return 'ㅍ';
            case 'b': return 'ㅠ';
            case 'n': return 'ㅜ';
            case 'm': return 'ㅡ';
            default: return 0;
        }
    }

    private static String compose(final int initial, final int medial, final int finalIndex) {
        return String.valueOf((char) (0xAC00 + ((initial * 21 + medial) * 28) + finalIndex));
    }

    private static int indexOf(final char[] values, final int value) {
        for (int i = 0; i < values.length; i++) {
            if (values[i] == value) return i;
        }
        return -1;
    }

    private static int combineMedial(final int first, final int second) {
        if (first == 8 && second == 0) return 9;   // ㅗ + ㅏ = ㅘ
        if (first == 8 && second == 1) return 10;  // ㅗ + ㅐ = ㅙ
        if (first == 8 && second == 20) return 11; // ㅗ + ㅣ = ㅚ
        if (first == 13 && second == 4) return 14; // ㅜ + ㅓ = ㅝ
        if (first == 13 && second == 5) return 15; // ㅜ + ㅔ = ㅞ
        if (first == 13 && second == 20) return 16;// ㅜ + ㅣ = ㅟ
        if (first == 18 && second == 20) return 19;// ㅡ + ㅣ = ㅢ
        return -1;
    }

    private static int firstMedialOfCompound(final int medial) {
        switch (medial) {
            case 9: case 10: case 11: return 8;
            case 14: case 15: case 16: return 13;
            case 19: return 18;
            default: return -1;
        }
    }

    private static int initialToFinal(final int initial) {
        switch (initial) {
            case 0: return 1;   // ㄱ
            case 1: return 2;   // ㄲ
            case 2: return 4;   // ㄴ
            case 3: return 7;   // ㄷ
            case 5: return 8;   // ㄹ
            case 6: return 16;  // ㅁ
            case 7: return 17;  // ㅂ
            case 9: return 19;  // ㅅ
            case 10: return 20; // ㅆ
            case 11: return 21; // ㅇ
            case 12: return 22; // ㅈ
            case 14: return 23; // ㅊ
            case 15: return 24; // ㅋ
            case 16: return 25; // ㅌ
            case 17: return 26; // ㅍ
            case 18: return 27; // ㅎ
            default: return 0;
        }
    }

    private static int finalToInitial(final int finalIndex) {
        switch (finalIndex) {
            case 1: return 0;
            case 2: return 1;
            case 4: return 2;
            case 7: return 3;
            case 8: return 5;
            case 16: return 6;
            case 17: return 7;
            case 19: return 9;
            case 20: return 10;
            case 21: return 11;
            case 22: return 12;
            case 23: return 14;
            case 24: return 15;
            case 25: return 16;
            case 26: return 17;
            case 27: return 18;
            default: return -1;
        }
    }

    private static int combineFinal(final int firstFinal, final int secondInitial) {
        if (firstFinal == 1 && secondInitial == 9) return 3;   // ㄳ
        if (firstFinal == 4 && secondInitial == 12) return 5;  // ㄵ
        if (firstFinal == 4 && secondInitial == 18) return 6;  // ㄶ
        if (firstFinal == 8 && secondInitial == 0) return 9;   // ㄺ
        if (firstFinal == 8 && secondInitial == 6) return 10;  // ㄻ
        if (firstFinal == 8 && secondInitial == 7) return 11;  // ㄼ
        if (firstFinal == 8 && secondInitial == 9) return 12;  // ㄽ
        if (firstFinal == 8 && secondInitial == 16) return 13; // ㄾ
        if (firstFinal == 8 && secondInitial == 17) return 14; // ㄿ
        if (firstFinal == 8 && secondInitial == 18) return 15; // ㅀ
        if (firstFinal == 17 && secondInitial == 9) return 18; // ㅄ
        return 0;
    }

    private static int firstFinalOfCompound(final int finalIndex) {
        switch (finalIndex) {
            case 3: return 1;
            case 5: case 6: return 4;
            case 9: case 10: case 11: case 12: case 13: case 14: case 15: return 8;
            case 18: return 17;
            default: return 0;
        }
    }

    private static int secondInitialOfCompound(final int finalIndex) {
        switch (finalIndex) {
            case 3: case 12: case 18: return 9;
            case 5: return 12;
            case 6: case 15: return 18;
            case 9: return 0;
            case 10: return 6;
            case 11: return 7;
            case 13: return 16;
            case 14: return 17;
            default: return -1;
        }
    }
}
