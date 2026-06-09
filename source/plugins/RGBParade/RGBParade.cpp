#include "RGBParade.h"
#include <stdio.h>
#include <algorithm>
#include <ffglex/FFGLScopedFBOBinding.h>

using namespace ffglex;

enum ParamType : FFUInt32
{
	PT_MODE,
	PT_GAIN,
	PT_SOFTNESS,
	PT_SAMPLES,
	PT_BG_OPACITY,
	PT_GRID_OPACITY,
	PT_QUALITY
};

static CFFGLPluginInfo PluginInfo(
	PluginFactory< RGBParade >,                             // Create method
	"RGBS",                                                 // Plugin unique ID
	"RGB Parade Scoper",                                    // Plugin name
	2,                                                      // API major version number
	1,                                                      // API minor version number
	1,                                                      // Plugin major version number
	0,                                                      // Plugin minor version number
	FF_EFFECT,                                              // Plugin type
	"Real-time RGB Parade, Overlay, and Luma waveform scope",// Plugin description
	"Resolume FFGL Plugin"                                  // About
);

static const char _vertexShaderCode[] = R"(#version 410 core
uniform vec2 MaxUV;

layout( location = 0 ) in vec4 vPosition;
layout( location = 1 ) in vec2 vUV;

out vec2 uv;
out vec2 normUV;

void main()
{
	gl_Position = vPosition;
	uv = vUV * MaxUV;
	normUV = vUV;
}
)";

static const char _fragmentShaderCode[] = R"(#version 410 core
uniform sampler2D InputTexture;
uniform vec2 MaxUV;

// Parameters
uniform float Mode;
uniform float Gain;
uniform float Softness;
uniform float Samples;
uniform float BGOpacity;
uniform float GridOpacity;

in vec2 uv;
in vec2 normUV;

out vec4 fragColor;

void main()
{
	vec4 bg = texture( InputTexture, uv );

	float intensity = normUV.y;
	int mode = int( Mode + 0.5 );
	
	// Determine the horizontal input coordinate (x_in) and scope channel
	float x_in = 0.0;
	int channel = -1; // -1: none, 0: Red, 1: Green, 2: Blue, 3: Luma
	
	if( mode == 0 )
	{
		// Parade mode: 3 columns with gaps
		// Column widths and gaps:
		// Red:   [0.02, 0.32] -> width 0.30, gap 0.03
		// Green: [0.35, 0.65] -> width 0.30, gap 0.03
		// Blue:  [0.68, 0.98] -> width 0.30, gap 0.02 margin
		if( normUV.x >= 0.02 && normUV.x <= 0.32 )
		{
			x_in = ( normUV.x - 0.02 ) / 0.30;
			channel = 0;
		}
		else if( normUV.x >= 0.35 && normUV.x <= 0.65 )
		{
			x_in = ( normUV.x - 0.35 ) / 0.30;
			channel = 1;
		}
		else if( normUV.x >= 0.68 && normUV.x <= 0.98 )
		{
			x_in = ( normUV.x - 0.68 ) / 0.30;
			channel = 2;
		}
	}
	else if( mode == 1 )
	{
		// Overlay mode
		x_in = normUV.x;
		channel = 3; // custom value to accumulate all R, G, B
	}
	else if( mode == 2 )
	{
		// Luma mode
		x_in = normUV.x;
		channel = 4; // Luma only
	}
	else if( mode == 3 )
	{
		// Red only
		x_in = normUV.x;
		channel = 0;
	}
	else if( mode == 4 )
	{
		// Green only
		x_in = normUV.x;
		channel = 1;
	}
	else if( mode == 5 )
	{
		// Blue only
		x_in = normUV.x;
		channel = 2;
	}

	vec3 traceColor = vec3( 0.0 );
	
	if( channel >= 0 )
	{
		// Map parameters
		int numSamples = int( mix( 16.0, 128.0, Samples ) );
		float s = mix( 0.0015, 0.02, Softness );
		float factor = 2.0 * s * s;
		
		float accumR = 0.0;
		float accumG = 0.0;
		float accumB = 0.0;
		float accumL = 0.0;
		
		// Unroll / loop optimization
		for( int i = 0; i < 128; i++ )
		{
			if( i >= numSamples )
				break;
				
			float y_in = ( float( i ) + 0.5 ) / float( numSamples );
			vec4 col = texture( InputTexture, vec2( x_in, y_in ) * MaxUV );
				
			if( channel == 0 )
			{
				float diff = abs( col.r - intensity );
				accumR += exp( -( diff * diff ) / factor ) * col.a;
			}
			else if( channel == 1 )
			{
				float diff = abs( col.g - intensity );
				accumG += exp( -( diff * diff ) / factor ) * col.a;
			}
			else if( channel == 2 )
			{
				float diff = abs( col.b - intensity );
				accumB += exp( -( diff * diff ) / factor ) * col.a;
			}
			else if( channel == 3 )
			{
				// Overlay mode: accumulate all channels
				float diffR = abs( col.r - intensity );
				float diffG = abs( col.g - intensity );
				float diffB = abs( col.b - intensity );
				accumR += exp( -( diffR * diffR ) / factor ) * col.a;
				accumG += exp( -( diffG * diffG ) / factor ) * col.a;
				accumB += exp( -( diffB * diffB ) / factor ) * col.a;
			}
			else if( channel == 4 )
			{
				float luma = dot( col.rgb, vec3( 0.2126, 0.7152, 0.0722 ) );
				float diff = abs( luma - intensity );
				accumL += exp( -( diff * diff ) / factor ) * col.a;
			}
		}
		
		float normFact = 1.0 / float( numSamples );
		float g = Gain * 15.0; // scaling factor
		
		if( channel == 0 )
		{
			traceColor = vec3( accumR * normFact * g, 0.0, 0.0 );
		}
		else if( channel == 1 )
		{
			traceColor = vec3( 0.0, accumG * normFact * g, 0.0 );
		}
		else if( channel == 2 )
		{
			traceColor = vec3( 0.0, 0.0, accumB * normFact * g );
		}
		else if( channel == 3 )
		{
			traceColor = vec3( accumR, accumG, accumB ) * normFact * g;
		}
		else if( channel == 4 )
		{
			traceColor = vec3( accumL * normFact * g );
		}
	}
	
	// Draw grid / graticule
	vec2 pixelSize = fwidth( normUV );
	float grid = 0.0;
	
	// Horizontal lines at 0.0, 0.25, 0.50, 0.75, 1.0
	grid += smoothstep( pixelSize.y * 1.5, pixelSize.y * 0.5, abs( normUV.y - 0.002 ) );
	grid += smoothstep( pixelSize.y * 1.5, pixelSize.y * 0.5, abs( normUV.y - 0.25 ) );
	grid += smoothstep( pixelSize.y * 1.5, pixelSize.y * 0.5, abs( normUV.y - 0.50 ) );
	grid += smoothstep( pixelSize.y * 1.5, pixelSize.y * 0.5, abs( normUV.y - 0.75 ) );
	grid += smoothstep( pixelSize.y * 1.5, pixelSize.y * 0.5, abs( normUV.y - 0.998 ) );
	
	// Vertical lines for Parade mode
	if( mode == 0 )
	{
		grid += smoothstep( pixelSize.x * 1.5, pixelSize.x * 0.5, abs( normUV.x - 0.335 ) );
		grid += smoothstep( pixelSize.x * 1.5, pixelSize.x * 0.5, abs( normUV.x - 0.665 ) );
	}
	
	grid = clamp( grid, 0.0, 1.0 );
	vec3 gridColor = vec3( 0.4 ) * GridOpacity * grid;
	
	// Combine background with trace and grid
	vec3 finalColor = bg.rgb * BGOpacity + traceColor + gridColor;
	
	// Premultiply alpha and output
	fragColor = vec4( clamp( finalColor, 0.0, 1.0 ), 1.0 );
}
)";

static const char _passthroughVertexShaderCode[] = R"(#version 410 core
layout( location = 0 ) in vec4 vPosition;
layout( location = 1 ) in vec2 vUV;
out vec2 uv;
void main()
{
	gl_Position = vPosition;
	uv = vUV;
}
)";

static const char _passthroughFragmentShaderCode[] = R"(#version 410 core
uniform sampler2D InputTexture;
in vec2 uv;
out vec4 fragColor;
void main()
{
	fragColor = texture( InputTexture, uv );
}
)";

RGBParade::RGBParade() :
	mode( 0.0f ), gain( 0.2f ), softness( 0.2f ), samples( 0.5f ), bg_opacity( 0.0f ), grid_opacity( 0.3f ), quality( 0.0f )
{
	SetMinInputs( 1 );
	SetMaxInputs( 1 );

	// Mode Option parameter: 6 options
	SetOptionParamInfo( PT_MODE, "Mode", 6, 0.0f );
	SetParamElementInfo( PT_MODE, 0, "Parade", 0.0f );
	SetParamElementInfo( PT_MODE, 1, "Overlay", 1.0f );
	SetParamElementInfo( PT_MODE, 2, "Luma", 2.0f );
	SetParamElementInfo( PT_MODE, 3, "Red", 3.0f );
	SetParamElementInfo( PT_MODE, 4, "Green", 4.0f );
	SetParamElementInfo( PT_MODE, 5, "Blue", 5.0f );

	// Standard parameters
	SetParamInfof( PT_GAIN, "Gain", FF_TYPE_STANDARD );
	SetParamInfof( PT_SOFTNESS, "Softness", FF_TYPE_STANDARD );
	SetParamInfof( PT_SAMPLES, "Samples", FF_TYPE_STANDARD );
	SetParamInfof( PT_BG_OPACITY, "BG Opacity", FF_TYPE_STANDARD );
	SetParamInfof( PT_GRID_OPACITY, "Grid Opacity", FF_TYPE_STANDARD );

	// Quality option parameter: 4 options
	SetOptionParamInfo( PT_QUALITY, "Quality", 4, 0.0f );
	SetParamElementInfo( PT_QUALITY, 0, "Full (1x)", 0.0f );
	SetParamElementInfo( PT_QUALITY, 1, "Half (1/2)", 1.0f );
	SetParamElementInfo( PT_QUALITY, 2, "Quarter (1/4)", 2.0f );
	SetParamElementInfo( PT_QUALITY, 3, "Eighth (1/8)", 3.0f );

	FFGLLog::LogToHost( "Created RGBParade effect" );
}

RGBParade::~RGBParade()
{
}

FFResult RGBParade::InitGL( const FFGLViewportStruct* vp )
{
	if( !shader.Compile( _vertexShaderCode, _fragmentShaderCode ) )
	{
		DeInitGL();
		return FF_FAIL;
	}
	if( !passthroughShader.Compile( _passthroughVertexShaderCode, _passthroughFragmentShaderCode ) )
	{
		DeInitGL();
		return FF_FAIL;
	}
	if( !quad.Initialise() )
	{
		DeInitGL();
		return FF_FAIL;
	}

	return CFFGLPlugin::InitGL( vp );
}

FFResult RGBParade::ProcessOpenGL( ProcessOpenGLStruct* pGL )
{
	if( pGL->numInputTextures < 1 )
		return FF_FAIL;

	if( pGL->inputTextures[ 0 ] == NULL )
		return FF_FAIL;

	int qMode = (int)( quality + 0.5f );

	if( qMode > 0 )
	{
		int divisor = 1 << qMode; // 1 -> 2, 2 -> 4, 3 -> 8
		int fboWidth = std::max( 16, (int)currentViewport.width / divisor );
		int fboHeight = std::max( 16, (int)currentViewport.height / divisor );

		// If FBO size changed, resize FBO
		if( fbo.GetWidth() != (GLuint)fboWidth || fbo.GetHeight() != (GLuint)fboHeight )
		{
			fbo.Release();
			if( !fbo.Initialise( fboWidth, fboHeight ) )
				return FF_FAIL;
		}

		// Bind FBO and draw scope into it
		{
			ScopedFBOBinding fboBinding( fbo.GetGLID(), ScopedFBOBinding::RB_REVERT );
			glViewport( 0, 0, fboWidth, fboHeight );

			// Clear FBO background (black)
			glClearColor( 0.0f, 0.0f, 0.0f, 0.0f );
			glClear( GL_COLOR_BUFFER_BIT );

			ScopedShaderBinding shaderBinding( shader.GetGLID() );
			ScopedSamplerActivation activateSampler( 0 );
			Scoped2DTextureBinding textureBinding( pGL->inputTextures[ 0 ]->Handle );

			shader.Set( "InputTexture", 0 );

			FFGLTexCoords maxCoords = GetMaxGLTexCoords( *pGL->inputTextures[ 0 ] );
			shader.Set( "MaxUV", maxCoords.s, maxCoords.t );

			shader.Set( "Mode", mode );
			shader.Set( "Gain", gain );
			shader.Set( "Softness", softness );
			shader.Set( "Samples", samples );
			shader.Set( "BGOpacity", bg_opacity );
			shader.Set( "GridOpacity", grid_opacity );

			quad.Draw();
		}

		// Restore host viewport
		glViewport( 0, 0, currentViewport.width, currentViewport.height );

		// Draw FBO texture to the screen (upscaling)
		{
			ScopedShaderBinding shaderBinding( passthroughShader.GetGLID() );
			ScopedSamplerActivation activateSampler( 0 );
			Scoped2DTextureBinding textureBinding( fbo.GetTextureInfo().Handle );

			passthroughShader.Set( "InputTexture", 0 );
			quad.Draw();
		}
	}
	else
	{
		// Render at full resolution directly
		ScopedShaderBinding shaderBinding( shader.GetGLID() );
		ScopedSamplerActivation activateSampler( 0 );
		Scoped2DTextureBinding textureBinding( pGL->inputTextures[ 0 ]->Handle );

		shader.Set( "InputTexture", 0 );

		FFGLTexCoords maxCoords = GetMaxGLTexCoords( *pGL->inputTextures[ 0 ] );
		shader.Set( "MaxUV", maxCoords.s, maxCoords.t );

		shader.Set( "Mode", mode );
		shader.Set( "Gain", gain );
		shader.Set( "Softness", softness );
		shader.Set( "Samples", samples );
		shader.Set( "BGOpacity", bg_opacity );
		shader.Set( "GridOpacity", grid_opacity );

		quad.Draw();
	}

	return FF_SUCCESS;
}

FFResult RGBParade::DeInitGL()
{
	shader.FreeGLResources();
	passthroughShader.FreeGLResources();
	quad.Release();
	fbo.Release();

	return FF_SUCCESS;
}

FFResult RGBParade::SetFloatParameter( unsigned int dwIndex, float value )
{
	switch( dwIndex )
	{
	case PT_MODE:
		mode = value;
		break;
	case PT_GAIN:
		gain = value;
		break;
	case PT_SOFTNESS:
		softness = value;
		break;
	case PT_SAMPLES:
		samples = value;
		break;
	case PT_BG_OPACITY:
		bg_opacity = value;
		break;
	case PT_GRID_OPACITY:
		grid_opacity = value;
		break;
	case PT_QUALITY:
		quality = value;
		break;
	default:
		return FF_FAIL;
	}

	return FF_SUCCESS;
}

float RGBParade::GetFloatParameter( unsigned int index )
{
	switch( index )
	{
	case PT_MODE:
		return mode;
	case PT_GAIN:
		return gain;
	case PT_SOFTNESS:
		return softness;
	case PT_SAMPLES:
		return samples;
	case PT_BG_OPACITY:
		return bg_opacity;
	case PT_GRID_OPACITY:
		return grid_opacity;
	case PT_QUALITY:
		return quality;
	}

	return 0.0f;
}

char* RGBParade::GetParameterDisplay( unsigned int index )
{
	static char displayValueBuffer[ 32 ];
	memset( displayValueBuffer, 0, sizeof( displayValueBuffer ) );

	switch( index )
	{
	case PT_MODE:
		{
			int m = (int)( mode + 0.5f );
			if( m == 0 ) return (char*)"Parade";
			if( m == 1 ) return (char*)"Overlay";
			if( m == 2 ) return (char*)"Luma";
			if( m == 3 ) return (char*)"Red";
			if( m == 4 ) return (char*)"Green";
			if( m == 5 ) return (char*)"Blue";
		}
		break;
	case PT_GAIN:
		snprintf( displayValueBuffer, sizeof( displayValueBuffer ), "%.1fx", gain * 10.0f );
		return displayValueBuffer;
	case PT_SOFTNESS:
		snprintf( displayValueBuffer, sizeof( displayValueBuffer ), "%.1f%%", softness * 100.0f );
		return displayValueBuffer;
	case PT_SAMPLES:
		{
			int s = (int)( 16.0f + samples * 112.0f );
			snprintf( displayValueBuffer, sizeof( displayValueBuffer ), "%d", s );
		}
		return displayValueBuffer;
	case PT_BG_OPACITY:
		snprintf( displayValueBuffer, sizeof( displayValueBuffer ), "%.1f%%", bg_opacity * 100.0f );
		return displayValueBuffer;
	case PT_GRID_OPACITY:
		snprintf( displayValueBuffer, sizeof( displayValueBuffer ), "%.1f%%", grid_opacity * 100.0f );
		return displayValueBuffer;
	case PT_QUALITY:
		{
			int q = (int)( quality + 0.5f );
			if( q == 0 ) return (char*)"Full";
			if( q == 1 ) return (char*)"1/2 Res";
			if( q == 2 ) return (char*)"1/4 Res";
			if( q == 3 ) return (char*)"1/8 Res";
		}
		break;
	}

	return (char*)FF_FAIL;
}
