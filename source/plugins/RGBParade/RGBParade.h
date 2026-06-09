#pragma once
#include <string>
#include <FFGLSDK.h>
#include <ffglex/FFGLFBO.h>

class RGBParade : public CFFGLPlugin
{
public:
	RGBParade();
	~RGBParade();

	//CFFGLPlugin
	FFResult InitGL( const FFGLViewportStruct* vp ) override;
	FFResult ProcessOpenGL( ProcessOpenGLStruct* pGL ) override;
	FFResult DeInitGL() override;

	FFResult SetFloatParameter( unsigned int dwIndex, float value ) override;
	float GetFloatParameter( unsigned int index ) override;
	char* GetParameterDisplay( unsigned int index ) override;

private:
	ffglex::FFGLShader shader;  //!< Utility to help us compile and link some shaders into a program.
	ffglex::FFGLScreenQuad quad;//!< Utility to help us render a full screen quad.

	ffglex::FFGLFBO fbo;
	ffglex::FFGLShader passthroughShader;

	float mode;
	float gain;
	float softness;
	float samples;
	float bg_opacity;
	float grid_opacity;
	float quality;
};
