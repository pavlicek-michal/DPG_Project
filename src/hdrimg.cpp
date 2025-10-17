// ================================================================
//
// hdrimg.cpp
//     This is the support to report messages and errors/
//       and debug bugs in nanoGOLEM.
//
// Class: CHDRImage
//
// Licence: The use of this C++ file is allowed only for the subject
// "Data structures for computer graphics", lectured by Vlastimil Havran,
// at Czech Technical University in Prague. Any other usage and distribution
// to any 3rd party, including its modified versions, requires written signed
// permission from Vlastimil Havran (havran_AT_fel.cvut.cz), see file doc/Licence.txt
//
// Last editing by Vlastimil Havran, February 2024

// Standard C++ headers
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#include <algorithm>
#include <glm/vec3.hpp>

// 3rd party library headers
#include "png.h"

// nanoGOLEM headers
#include "configg.h"
#include "basstr.h"
#include "colorfs.h"
#include "hdrimg.h"
#include "rnd.h"
#include "talloc.h"
//#include "vector2.h"

__BEGIN_GOLEM_SOURCE

// Copy constructor
CHDRImage::CHDRImage(const CHDRImage &src)
{
  this->cols = 0;
  this->Allocate(src.width, src.height);
  this->filenameRead = src.filenameRead; // if read, then filename
  this->gname = src.gname; // the name without extension and path
  this->CopyDataFromArray(width, height, 3, src.cols, width, 0, 0, false);
}

// More complex copy constructor
CHDRImage::CHDRImage(const CHDRImage &src, int pseudoColorTechnique,
		     bool copyImage, int widthBargraph, int borderBargraph)
{
  this->cols = 0;
  this->Allocate(src.GetWidth() + widthBargraph + borderBargraph,
		 src.GetHeight());
  int w2 = src.GetWidth();
  for (int y = 0; y < height; y++) {
    if (copyImage) {
      for (int x = 0; x < w2; x++) {
	int wi = (w2*y+x)*3; // source
	int wo = (width*y+x)*3; // target
	cols[wo+0] = src.cols[wi+0];
	cols[wo+1] = src.cols[wi+1];
	cols[wo+2] = src.cols[wi+2];
	//setRGB_XY(x, y, imgBTF[i], imgBTF[i+1], imgBTF[i+2]);
      } // for x
    }
    if (1) {
      // copy the bargraph values to the right
      CColor RGB;
      float value = (float)(height-y)/(float)height; // get the color
      GetPseudoColor(pseudoColorTechnique, value, 0.0, 1.0, RGB);
      for (int x = w2; x < w2 + borderBargraph; x++) {
	SetRGB_XY(x, y, 0, 0, 0); // make it black
      }
      for (int x = w2 + borderBargraph; x < width; x++) {
	SetRGB_XY(x, y, RGB[0], RGB[1], RGB[2]);	
      }
    }
  } // for y
  return;
}

// Returns maximum value
float
CHDRImage::GetMaxValue(CColor &rgb) const
{
  float lum[3]; // storing maximum luminance here for all channels
  float ml = 0;
  for (int y = 0; y < height; y++) {
    for (int x = 0; x < width; x++) {
      lum[0] = GetValueChannel(x, y, 0);
      lum[1] = GetValueChannel(x, y, 1);
      lum[2] = GetValueChannel(x, y, 2);
      float l = Luminance(lum);
      if (l > ml) {
	ml = l;
	rgb[0] = lum[0];
	rgb[1] = lum[1];
	rgb[2] = lum[2];
      }
    } // for x
  } // for y
  return ml;
}

void
CHDRImage::Multiply(float coeff, int x1, int y1, int x2, int y2)
{
  if (x2 < 0)
    x2 = width;
  if (y2 < 0)
    y2 = height;
  
  for (int y=y1; y < y2; y++) {
    for (int x=x1; x < x2; x++) {
      int ww = (width * y + x)*3;
      for (int isp=0; isp < 3; isp++) {
	cols[ww+isp] *= coeff;
      }
    } // for jcol
  } // for irow
}

void
CHDRImage::MakeWholeGray()
{
  for (int y=0; y < height; y++) {
    for (int x=0; x < width; x++) {
      int ww = (width * y + x)*3;
      float lum = Luminance(cols+ww);
      // turn it to gray, whole image
      cols[ww+0] = lum;
      cols[ww+1] = lum;
      cols[ww+2] = lum;
    } // for jcol
  } // for irow
  return;
}

float
CHDRImage::MinLuminanceValue() const
{
  float minValue = 1e31f;

  for (int y=0; y < height; y++) {
    for (int x=0; x < width; x++) {
      int ww = (width * y + x)*3;
      float lum = Luminance(cols+ww);
      if (lum < minValue) {
	minValue = lum;
      }
    } // for jcol
  } // for irow

  // return the minimumValue
  return minValue;
}

float
CHDRImage::MaxLuminanceValue() const
{
  float maxValue = -1e31f;

  for (int y=0; y < height; y++) {
    for (int x=0; x < width; x++) {
      int ww = (width * y + x)*3;
      float lum = Luminance(cols+ww);
      if (lum > maxValue) {
	maxValue = lum;
      }
    } // for jcol
  } // for irow

  // return the ratio of white pixels
  return maxValue;
}


// Computes percentile between values (darkest=0.0 and brightest=1.0)
float
CHDRImage::PercentileLuminanceValue(float ratio) const
{
  //float maxValue = -1e31;
  std::vector<float> myvector;
  // to speed up the filling with the data
  myvector.reserve(height*width);

  for (int y=0; y < height; y++) {
    for (int x=0; x < width; x++) {
      int ww = (width * y + x)*3;
      float lum = Luminance(cols+ww);
      myvector.push_back(lum);
    } // for jcol
  } // for irow

  if (ratio < 0.0) ratio = 0.0;
  if (ratio > 1.0) ratio = 1.0;
  int totalcnt = height*width;
  int position = (int)((float)totalcnt*ratio);
  // rearranges the elements
  std::nth_element (myvector.begin(), myvector.begin()+position, myvector.end());
  // It should return the ratio-th element value
  float lum = myvector[position];
  int cnt = 0;
  for (int i = 0; i < totalcnt; i++) {
    if (myvector[i] <= lum)
      cnt++;
  }

  STATS << "cnt= " << cnt << " totalcnt= " << totalcnt
	<< " ratio= " << (float)cnt/(float)totalcnt << endl;
  
  // return the ratio of white pixels
  return lum;
}

// the whole image is filled in by the same color
void
CHDRImage::SetConstant(float r, float g, float b)
{
  // Copy the data from PNG representation
  for (int y=0; y < height; y++) {
    for (int x=0; x < width; x++) {
      int ww = (width * y + x)*3;
      // set it to the output format as required by RGBE_WRITE
      cols[ww+0] = r;
      cols[ww+1] = g;
      cols[ww+2] = b;
    } // for jcol
  } // for irow
  return;
}

int
CHDRImage::SetsPseudocolor(CHDRImage &i2, int pseudoColorTechnique,
			   float lowerBound, float upperBound) const
{
  int w2 = Min(i2.width, width);
  int h2 = Min(i2.height, height);
  //bool differ = false;
  if ((i2.width != width)||
      (i2.height != height)) {
    WARNING << "The size of image differ, selecting smaller sizes: "
	    << w2 << " x " << h2 << endl;
    //differ = true;
  }
  // Copy the data from PNG representation
  CColor RGB;
  for (int y=0; y < h2; y++) {
    for (int x=0; x < w2; x++) {
      int ww = (width * y + x)*3;
      float lum1 = Luminance(&(cols[ww+0])); // of this image
      GetPseudoColor(pseudoColorTechnique, lum1, lowerBound, upperBound, RGB);
      i2.SetValueChannel(x, y, 0, RGB[0]);
      i2.SetValueChannel(x, y, 1, RGB[1]);
      i2.SetValueChannel(x, y, 2, RGB[2]);
    } // for jcol
  } // for irow
  return false; // done
}

void
CHDRImage::CopyDataFromArray(int nwidth, int nheight, int channels,
			     float *buffer, int bufferwidth,
			     int xoffset, int yoffset,
			     bool flipVertically)
{
  // Copy the data from buffer
  for (int y=0; y < nheight; y++) {
    if (y+yoffset < 0)
      continue;
    if (y+yoffset >= height)
      break;
    for (int x=0; x < nwidth; x++) {
      if (x+xoffset < 0)
	continue;
      if (x+xoffset >= width)
	break;
      // index for storing data
      int si = (width * (y+yoffset) + x+xoffset);
      // index for reading data
      int ri;
      if (flipVertically) // flipping image vertically
	ri = (bufferwidth * (nheight - y) + x);
	  else
        ri = (bufferwidth * y + x);
      if ((channels == 3)||(channels==4)) {
	//indexes are the same, it can be either RGB or RGBA image
	// our image here has 3 channels
	// source buffer has 3 channels
	si *= 3;
	ri *= channels;
	cols[si] = buffer[ri];
	cols[si+1] = buffer[ri+1];
	cols[si+2] = buffer[ri+2];
      } else {
	// read index different to write index
	// our image here has 3 channels
	// source buffer has 1 channels
	si *= 3;
	ri *= channels;
	cols[si] = buffer[ri]; // copy the first channel to all three channels
	bool copyToAll = true;
	if (copyToAll) {
	  cols[si+1] = buffer[ri];
	  cols[si+2] = buffer[ri];
	}
	else {
	  if (channels == 2) {
	    // we have also the second channel
	    cols[si+1] = buffer[ri+1];	  
	  }
	  cols[si+2] = 0; // the last channel set to zero
	}
      } // channel = 1 or channel = 2
    } // for jcol
  } // for irow
  return;
}

__END_GOLEM_SOURCE

