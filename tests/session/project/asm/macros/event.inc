	@ Locks the player.
	.macro lock
	.byte 1
	.endm

	@ Shows a message.
	@ The text is a label.
	.macro msgbox text:req, type=MSGBOX_DEFAULT
	.byte 2
	.endm

	.macro setvar destination:req, value:req
	.byte 3
	.endm

	.macro applymovement localId:req, movements:req, map
	.byte 4
	.endm

	.macro special function:req
	.byte 5
	.endm

	.macro trainerbattle type:req, trainer:req, args:vararg
	.byte 6
	.endm

	.macro end
	.byte 7
	.endm
