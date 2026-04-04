/**
 * @typedef {string | number | boolean | null} CompositeLiteralValue
 */

/**
 * @typedef {Object} CompositeExpressionValue
 * @property {string} expr
 */

/**
 * @typedef {Object} CompositeRefValue
 * @property {string} ref
 */

/**
 * @typedef {Object} NumericChoice
 * @property {string} displayName
 * @property {number} value
 */

/**
 * @typedef {Object} LookupChoice
 * @property {string} displayName
 * @property {string | number} value
 */

/**
 * @typedef {Object} AbstractParameterDescriptorBase
 * @property {string} id
 * @property {string} displayName
 * @property {string=} unit
 * @property {string=} icon
 */

/**
 * @typedef {AbstractParameterDescriptorBase & {
 *   type: 'Slider',
 *   minValue: number,
 *   maxValue: number,
 *   defaultValue: number
 * }} SliderParameterDescriptor
 */

/**
 * @typedef {AbstractParameterDescriptorBase & {
 *   type: 'Toggle',
 *   defaultValue: boolean | number
 * }} ToggleParameterDescriptor
 */

/**
 * @typedef {AbstractParameterDescriptorBase & {
 *   type: 'Select',
 *   defaultValue: number,
 *   minValue?: number,
 *   maxValue?: number,
 *   choices?: Array<NumericChoice>
 * }} SelectParameterDescriptor
 */

/**
 * @typedef {AbstractParameterDescriptorBase & {
 *   type: 'Lookup',
 *   defaultChoice?: number,
 *   choices?: Array<LookupChoice>,
 *   builtInType?: string
 * }} LookupParameterDescriptor
 */

/**
 * @typedef {SliderParameterDescriptor | ToggleParameterDescriptor | SelectParameterDescriptor | LookupParameterDescriptor} AbstractParameterDescriptor
 */

/**
 * @typedef {CompositeLiteralValue | CompositeExpressionValue | CompositeRefValue} CompositeStageParameterValue
 */

/**
 * @typedef {Object} StageSpec
 * @property {number} stageIndex
 * @property {string} effectId
 * @property {Record<string, CompositeStageParameterValue>} parameters
 */

/**
 * @typedef {Object} CompositeEffectSpec
 * @property {string} id
 * @property {string} displayName
 * @property {string=} description
 * @property {Array<string> | string=} tags
 * @property {number=} version
 * @property {Array<AbstractParameterDescriptor>} abstractParameters
 * @property {Array<StageSpec>} stages
 */

/**
 * This module only provides shared typedefs for the composite parser.
 * @returns {void}
 */
export {};