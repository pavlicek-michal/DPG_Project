// ================================================================
//
// hdrimg.h
//     This is the support to report messages, errors,
//       and to debug bugs in nanoGOLEM.
//
// Class: CHDRImage
//
// Licence: The use of this C++ file is allowed only for the subject
// "Data structures for computer graphics", lectured by Vlastimil Havran,
// at Czech Technical University in Prague. Any other usage and distribution
// to any 3rd party, including its modified versions, requires written signed
// permission from Vlastimil Havran (havran_AT_fel.cvut.cz), see file doc/Licence.txt
//
// Last editing by Vlastimil Havran, February 2023.

#ifndef __HDRIMG_H__
#define __HDRIMG_H__

// standard headers
#include <cassert>
#include <glm/vec3.hpp>

// nanoGOLEM headers
#include "configh.h"
#include "basrnd.h"
#include "color.h"
#include "coords3d.h"

__BEGIN_GOLEM_HEADER

// This is the class for HDR image
class CHDRImage
{
protected:
  int width, height;
  // each pixel takes 3 float32, each component can be of any value...
  float *cols;
  string filenameRead; // if read, then filename
  string gname; // the name without extension and path
public:
  CHDRImage():width(0), height(0), cols(0) { }
  CHDRImage(const CHDRImage &src); // copy constructor
  // copy constructor with possibly making bargraph on the right
  CHDRImage(const CHDRImage &src, int pseudoColorTechnique,
	    bool copyImage = true, int widthBargraph = 30, int borderBargraph = 5);
  virtual ~CHDRImage() { delete []cols;}

  // load/save the data from HDR and PNG format
  // returns false on error
  bool LoadHDR(const string &fileName);
  bool LoadPNG(const string &fileName);
  bool SaveHDR(const string &fileName, bool verbose = false);
  bool SavePNG(const string &fileName);
  void CopyDataFromArray(int nwidth, int nheight, int channels,
			 float *buffer, int bufferWidth,
			 int xoffset, int yoffset,
			 bool flipVertically=false);
  virtual void Allocate(int nwidth, int nheight) {
    delete []cols;
    width = nwidth;
    height = nheight;
    int nmax = 3 * height * width;
    cols = new float[nmax];
    assert(cols);
    for (int i = 0; i < nmax; i++) cols[i] = 0;
  }
  int GetWidth() const { return width;}
  int GetHeight() const { return height;}
  
  const string GetName() const {return gname;}
  const string GetFileName() const {return filenameRead;}
  
  // get value RGB for a particular theta and phi, when we assume
  // that the HDR image is the environment map
  void SetValueChannel(int x, int y, int isp, float value) {
    assert((x >= 0)&&(x < width));
    assert((y >= 0)&&(y < height));
    cols[(width * y + x)*3 + isp] = value;
  }
  // get value RGB for a particular theta and phi, when we assume
  // that the HDR image is the environment map
  float GetValueChannel(int x, int y, int isp) const {
    assert((x >= 0)&&(x < width));
    assert((y >= 0)&&(y < height));
    return cols[(width * y + x)*3 + isp];
  }

  // Returns maximum value
  float GetMaxValue(CColor &col) const;
  
  // get the color when indexed as image
  bool GetRGB_XY(int x, int y, CColor &col) const;
  // access directly to the triple of floats
  float* GetRGB_XY(int x, int y) {return cols+3*(width*y+x);}
  // raw access to the data from beginning
  float *GetBuf() {return cols;}

  // get the color when indexed as image
  bool SetRGB_XY(int x, int y, float r, float g, float b);

  // the whole image is filled in by the same color
  void SetConstant(float r, float g, float b);

  void Multiply(float coeff, int x1=0, int y1=0, int x2=-1, int y2=-1);
  void MakeWholeGray();
  float MinLuminanceValue() const;
  float MaxLuminanceValue() const;
  // Computes percentile between values (darkest=0.0 and brightest=1.0)
  float PercentileLuminanceValue(float ratio) const;

  // Set pseudocolor from image to the output i2 image
  int SetsPseudocolor(CHDRImage &i2, int pseudoColorTechnique,
		      float lowerBound, float upperBound) const;
};

// get the color when indexed as image
inline bool
CHDRImage::GetRGB_XY(int x, int y, CColor &col) const
{
  if ((x < 0)||(x >= width)) return true; // error
  if ((y < 0)||(y >= height)) return true; // error
  int itt = (width*y+x)*3;
  col[0] = cols[itt]; // red
  col[1] = cols[itt+1]; // green
  col[2] = cols[itt+2]; // blue
  return false;
}

// get the color when indexed as image
inline bool
CHDRImage::SetRGB_XY(int x, int y, float r, float g, float b)
{
  if ((x < 0)||(x >= width)) return true; // error
  if ((y < 0)||(y >= height)) return true; // error
  int itt = (width*y+x)*3;
  cols[itt] = r;
  cols[itt+1] = g;
  cols[itt+2] = b;
  return false;
}

__END_GOLEM_HEADER

#endif // __HDRIMG_H__

