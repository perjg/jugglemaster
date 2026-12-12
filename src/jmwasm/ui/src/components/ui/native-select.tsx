import * as React from "react";
import { IconChevronDown } from "@tabler/icons-react";

import { cn } from "@/lib/utils";

// A native select with the combobox's chevron, inset like the text
function NativeSelect({ className, children, ...props }: React.ComponentProps<"select">) {
  return (
    <div className="relative w-full">
      <select
        data-slot="native-select"
        className={cn(
          "flex h-9 w-full appearance-none rounded-md border border-input bg-transparent py-2 pl-3 pr-9 text-[16px] sm:text-sm shadow-sm focus-visible:outline-none focus-visible:ring-1 focus-visible:ring-ring disabled:cursor-not-allowed disabled:opacity-50",
          className
        )}
        {...props}
      >
        {children}
      </select>
      <IconChevronDown className="text-muted-foreground size-4 pointer-events-none absolute right-3 top-1/2 -translate-y-1/2" />
    </div>
  );
}

export { NativeSelect };
