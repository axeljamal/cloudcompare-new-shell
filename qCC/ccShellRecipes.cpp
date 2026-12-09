// ##########################################################################
// #                                                                        #
// #                              CLOUDCOMPARE                              #
// #                                                                        #
// #  This program is free software; you can redistribute it and/or modify  #
// #  it under the terms of the GNU General Public License as published by  #
// #  the Free Software Foundation; version 2 or later of the License.      #
// #                                                                        #
// #  This program is distributed in the hope that it will be useful,       #
// #  but WITHOUT ANY WARRANTY; without even the implied warranty of        #
// #  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the          #
// #  GNU General Public License for more details.                          #
// #                                                                        #
// ##########################################################################

// The layout recipes of the most-used dialogs (new shell only), one function per dialog.
//
// A recipe names the widgets of the dialog's .ui file, row by row: what stands on the left
// (a label, or the tick box / radio button that carries the text) and what stands on the
// right. ccShellDialogs moves those widgets into one aligned grid when the dialog opens.
// The .ui files are not edited, and no text is changed.
//
// Rules when writing one:
//  - every named input control of a re-laid container must be listed (the recipe is refused
//    otherwise, see ccShellDialogs::ApplyRecipe): an option must never get lost;
//  - a frame or group box that the dialog's code (or a connection in the .ui file) enables,
//    disables, shows or hides is moved whole: list it with 'unit';
//  - add the class to RECIPES in shell-tests/compare.py.

#include "ccShellDialogs.h"

using ccShellDialogs::Block;
using ccShellDialogs::Recipe;
using ccShellDialogs::Row;

namespace
{
	//! Compute normals (normalComputationDlg.ui)
	void ComputeNormals()
	{
		Recipe recipe;
		recipe.blocks = {
		    Block{"surfaceGroupBox", {
		                                 Row{"label", {"localModelComboBox"}},
		                             }},
		    Block{"neighborsGroupBox", {
		                                   // (gridAngleFrame is enabled by the tick box, through a connection of the .ui file)
		                                   Row{"useScanGridCheckBox", {"gridAngleFrame"}, true},
		                                   Row{"label_4", {"label_2", "radiusDoubleSpinBox", "autoRadiusToolButton"}},
		                               }},
		    Block{"normalsOrientGroupBox", {
		                                       Row{"scanGridsOrientCheckBox", {}},
		                                       Row{"sensorOrientCheckBox", {}},
		                                       Row{"preferredOrientRadioButton", {"preferredOrientationComboBox"}},
		                                       Row{"mstOrientRadioButton", {"mstNeighborsSpinBox"}},
		                                   }},
		};
		recipe.titleOnDefaultButton = true;
		ccShellDialogs::Register("ccNormalComputationDlg", recipe);
	}

	//! Sub sampling (subsamplingDlg.ui)
	/** The "Use active SF" section is already a small table (min / max): it keeps its own layout. **/
	void Subsampling()
	{
		Recipe recipe;
		recipe.blocks = {
		    Block{"mainParamGroupBox", {
		                                   Row{"label_4", {"samplingMethodComboBox"}},
		                                   Row{"labelSliderMin", {"labelSliderMax"}},
		                                   Row{"", {"slider"}},
		                                   Row{"valueLabel", {"valueDoubleSpinBox"}},
		                               }},
		};
		recipe.titleOnDefaultButton = true;
		ccShellDialogs::Register("ccSubsamplingDlg", recipe);
	}

	//! Statistical Outlier Removal (sorFilterDlg.ui)
	void SorFilter()
	{
		Recipe recipe;
		recipe.blocks = {
		    Block{"", {
		                  Row{"label", {"knnSpinBox"}},
		                  Row{"label_4", {"nSigmaDoubleSpinBox"}},
		                  Row{"label_3", {"maxThreadCountSpinBox"}},
		                  Row{"label_2", {}}, // (the note on the max distance)
		              }},
		};
		ccShellDialogs::Register("ccSORFilterDlg", recipe);
	}

	//! Filter noise (noiseFilterDlg.ui)
	void NoiseFilter()
	{
		Recipe recipe;
		recipe.blocks = {
		    Block{"groupBox", {
		                          Row{"knnRadioButton", {"knnSpinBox"}},
		                          Row{"radiusRadioButton", {"radiusDoubleSpinBox"}},
		                      }},
		    Block{"groupBox_2", {
		                            Row{"relativeRadioButton", {"nSigmaDoubleSpinBox"}},
		                            Row{"absErrorRadioButton", {"absErrorDoubleSpinBox"}},
		                        }},
		    Block{"groupBox_3", {
		                            Row{"label_3", {"maxThreadCountSpinBox"}},
		                        }},
		};
		recipe.titleOnDefaultButton = true;
		ccShellDialogs::Register("ccNoiseFilterDlg", recipe);
	}

	//! Scale / multiply (scaleDlg.ui)
	void Scale()
	{
		Recipe recipe;
		recipe.blocks = {
		    Block{"", {
		                  Row{"label1", {"fxSpinBox"}},
		                  Row{"label2", {"fySpinBox"}},
		                  Row{"label3", {"fzSpinBox"}},
		                  Row{"sameForAllCheckBox", {}},
		                  Row{"keepInPlaceCheckBox", {}},
		                  Row{"rescaleGlobalShiftCheckBox", {}},
		              }},
		};
		ccShellDialogs::Register("ccScaleDlg", recipe);
	}

	//! Compute Octree (computeOctreeDlg.ui)
	void ComputeOctree()
	{
		Recipe recipe;
		recipe.blocks = {
		    Block{"groupBox", {
		                          Row{"defaultRadioButton", {}},
		                          Row{"cellSizeRadioButton", {"cellSizeDoubleSpinBox"}},
		                          Row{"customBBRadioButton", {"customBBToolButton"}},
		                      }},
		};
		recipe.titleOnDefaultButton = true;
		ccShellDialogs::Register("ccComputeOctreeDlg", recipe);
	}

	//! Distance computation, cloud/cloud and cloud/mesh (comparisonDlg.ui)
	/** The compared / reference names above the tabs are already a form, the 'Approximate distances' page
	    is one results block, and the bottom row is plain buttons: they are left as they are. **/
	void Comparison()
	{
		Recipe recipe;
		recipe.blocks = {
		    Block{"generalParamsTab", {
		                                  Row{"label_5", {"octreeLevelComboBox"}},
		                                  Row{"maxDistCheckBox", {"maxSearchDistSpinBox"}},
		                                  Row{"signedDistCheckBox", {"flipNormalsCheckBox", "robustCheckBox"}},
		                                  Row{"split3DCheckBox", {}},
		                                  Row{"compute2DCheckBox", {}},
		                                  Row{"filterVisibilityCheckBox", {}},
		                                  // (threadCountFrame is enabled by the tick box, through a connection of the .ui file)
		                                  Row{"multiThreadedCheckBox", {"threadCountFrame"}, true},
		                              }},
		    Block{"localModelingTab", {
		                                  Row{"label_3", {"localModelComboBox"}},
		                                  // (enabled by ccComparisonDlg::localModelChanged)
		                                  Row{"", {"localModelParamsFrame"}, true},
		                              }},
		};
		ccShellDialogs::Register("ccComparisonDlg", recipe);
	}

	//! Clouds registration (registrationDlg.ui)
	/** The 'Role assignation' section (the two names and the swap button) is already a grid: left as it is. **/
	void Registration()
	{
		Recipe recipe;
		recipe.blocks = {
		    Block{"tabStdParams", {
		                              Row{"iterationsCriterion", {"maxIterationCount"}},
		                              Row{"errorCriterion", {"rmsDifferenceLineEdit"}},
		                              Row{"label_4", {"overlapSpinBox"}},
		                              Row{"", {"adjustScaleGroupBox"}, true}, // (a section that can be ticked, with its range)
		                              Row{"label_5", {"normalsComboBox"}},
		                              Row{"label_6", {"maxThreadCountSpinBox"}},
		                          }},
		    Block{"tabResearchParams", {
		                                   Row{"label", {"randomSamplingLimitSpinBox"}},
		                                   Row{"label_2", {"rotComboBox"}},
		                                   Row{"label_3", {"TxCheckBox", "TyCheckBox", "TzCheckBox"}},
		                                   Row{"pointsRemoval", {}},
		                                   Row{"checkBoxUseDataSFAsWeights", {}},
		                                   Row{"checkBoxUseModelSFAsWeights", {}},
		                                   Row{"useC2MSignedDistancesCheckBox", {"robustC2MDistsCheckBox"}},
		                               }},
		};
		ccShellDialogs::Register("ccRegistrationDlg", recipe);
	}

	//! Apply transformation (applyTransformationDlg.ui)
	/** Every tab page is a grid of values (the matrix, an axis, angles, a translation): they are left as they are.
	    Only the two options under the tabs are loose. **/
	void ApplyTransformation()
	{
		Recipe recipe;
		recipe.blocks = {
		    Block{"frame", {
		                       Row{"inverseCheckBox", {}},
		                       Row{"applyToGlobalCheckBox", {}},
		                   }},
		};
		recipe.titleOnDefaultButton = true;
		ccShellDialogs::Register("ccApplyTransformationDlg", recipe);
	}

	//! Open ASCII file (libs/qCC_io/ui/openAsciiFileDlg.ui)
	/** A wide dialog around the preview table, whose column drop-downs are created at run time: the table is moved whole.
	    So are the "Choose an attribute" line and the bottom row, which the dialog disables as one while it reads the file
	    (max points per cloud stays in it for that reason). **/
	void AsciiOpen()
	{
		Recipe recipe;
		recipe.blocks = {
		    Block{"", {
		                  Row{"label_3", {"lineEditFileName"}},
		                  Row{"", {"frame"}, true},
		                  Row{"headerLabel", {}},
		                  Row{"columnsTruncatedLabel", {}},
		                  Row{"", {"scrollArea"}, true},
		                  Row{},
		                  Row{"label_2", {"lineEditSeparator", "asciiCodeLabel", "toolButtonShortcutSpace", "toolButtonShortcutComma", "toolButtonShortcutSemicolon"}},
		                  Row{"commaDecimalCheckBox", {}},
		                  Row{"show2DLabelsCheckBox", {}},
		                  Row{"label_4", {"spinBoxSkipLines", "commentLinesSkippedLabel"}},
		                  Row{"extractSFNamesFrom1stLineCheckBox", {}},
		                  // (shown by the dialog when four columns are quaternion fields)
		                  Row{"", {"quaternionFrame"}, true},
		                  Row{},
		                  Row{"", {"buttonWidget"}, true},
		              }},
		};
		recipe.wide = true;
		ccShellDialogs::Register("AsciiOpenDlg", recipe);
	}
} // namespace

void ccShellDialogs::RegisterAllRecipes()
{
	ComputeNormals();
	Subsampling();
	SorFilter();
	NoiseFilter();
	Scale();
	ComputeOctree();
	Comparison();
	Registration();
	ApplyTransformation();
	AsciiOpen();
}
