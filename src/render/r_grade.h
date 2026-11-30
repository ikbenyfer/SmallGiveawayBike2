/* Kleurgrading: bouwt een 3D-LUT (size^3 RGB8) op de CPU. Thread-safe (geen GL). */
#ifndef SGB_R_GRADE_H
#define SGB_R_GRADE_H

/* Standaardlook: licht ontkleurd, warm, filmisch (iets opgetilde zwarten, zachte schouder). */
void grade_build_lut(unsigned char *out, int size);

#endif
